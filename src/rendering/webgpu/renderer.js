// One command buffer per ImGui frame. Every material samples the exact prefix
// of the scene that came before its callback, including earlier glass passes.
const triangle = `
@vertex fn vs(@builtin(vertex_index) i: u32) -> @builtin(position) vec4f {
  let uv = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
  return vec4f(uv * 2.0 - 1.0, 0.0, 1.0);
}`;

const meshShader = `
struct Vertex {
  @builtin(position) position: vec4f,
  @location(0) uv: vec2f,
  @location(1) color: vec4f
}
@group(0) @binding(0) var<uniform> size: vec2f;
@group(0) @binding(1) var image: texture_2d<f32>;
@group(0) @binding(2) var bilinear: sampler;
@vertex fn vs(@location(0) pos: vec2f, @location(1) uv: vec2f,
              @location(2) color: vec4f) -> Vertex {
  let clip = pos / size * vec2f(2., -2.) + vec2f(-1., 1.);
  return Vertex(vec4f(clip, 0., 1.), uv, color);
}
@fragment fn fs(v: Vertex) -> @location(0) vec4f {
  return v.color * textureSample(image, bilinear, v.uv);
}`;

// Each mip contains the copied rectangle in its top left. Only sample its
// initialized part. Using a ratio also handles odd extents at the window edge.
const downsample = `
@group(0) @binding(0) var<uniform> stepUV: vec2f;
@group(0) @binding(1) var image: texture_2d<f32>;
@group(0) @binding(2) var bilinear: sampler;
@fragment fn fs(@builtin(position) pos: vec4f) -> @location(0) vec4f {
  return textureSampleLevel(image, bilinear, pos.xy * stepUV, 0.);
}`;

export async function createRenderer(canvas, material, fail) {
  if (!window.isSecureContext)
    throw Error("WebGPU requires HTTPS or a server on this device's localhost.");
  if (!navigator.gpu) throw Error("WebGPU is unavailable in this browser.");
  const adapter = await navigator.gpu.requestAdapter() ??
    await navigator.gpu.requestAdapter({featureLevel: "compatibility"});
  if (!adapter) throw Error("The browser could not find a WebGPU adapter.");
  const timing = adapter.features.has("timestamp-query");
  const device = await adapter.requestDevice({requiredFeatures: timing ? ["timestamp-query"] : []});
  try {
    const context = canvas.getContext("webgpu");
    if (!context) throw Error("WebGPU canvas unavailable.");
    const format = navigator.gpu.getPreferredCanvasFormat();
    context.configure({device, format, alphaMode: "opaque",
      usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.COPY_SRC});

    const module = code => device.createShaderModule({code});
    const mesh = module(meshShader);
    const fullscreen = module(triangle);
    const pipeline = (label, vertex, fragment, target = {format}) =>
      device.createRenderPipelineAsync({label, layout: "auto", vertex,
        fragment: {...fragment, targets: [target]}, primitive: {topology: "triangle-list"}});
    const layout = {arrayStride: 20, attributes: [
      {shaderLocation: 0, offset: 0, format: "float32x2"},
      {shaderLocation: 1, offset: 8, format: "float32x2"},
      {shaderLocation: 2, offset: 16, format: "unorm8x4"}]};
    const blend = {color: {srcFactor: "src-alpha", dstFactor: "one-minus-src-alpha"},
                   alpha: {srcFactor: "one", dstFactor: "one-minus-src-alpha"}};
    const [ui, mip, glass] = await Promise.all([
      pipeline("ImGui", {module: mesh, entryPoint: "vs", buffers: [layout]},
        {module: mesh, entryPoint: "fs"}, {format, blend}),
      pipeline("Backdrop filter", {module: fullscreen, entryPoint: "vs"},
        {module: module(downsample), entryPoint: "fs"}),
      pipeline("MacUI glass", {module: fullscreen, entryPoint: "vs"},
        {module: module(material), entryPoint: "main"}, {format, blend})]);
    const info = adapter.info;
    const name = info?.description || info?.architecture || info?.vendor || "Browser adapter";
    const renderer = new Renderer(device, context, format, ui, mip, glass, name, timing);
    device.lost.then(info => fail("WebGPU device lost. Reload the page. " + info.message));
    device.addEventListener("uncapturederror", e => fail(e.error.message));
    return renderer;
  } catch (error) {
    device.destroy();
    throw error;
  }
}

class Renderer {
  constructor(device, context, format, ui, mip, glass, deviceName, timing) {
    Object.assign(this, {device, context, format, ui, mip, glassPipeline: glass, deviceName});
    this.api = "WebGPU";
    this.maxDimension = device.limits.maxTextureDimension2D;
    this.textures = new Map();
    this.sampler = device.createSampler({magFilter: "linear", minFilter: "linear",
                                         mipmapFilter: "linear"});
    this.screen = this.buffer(8, GPUBufferUsage.UNIFORM);
    this.packets = [];
    this.gpuMs = -1;
    if (timing) {
      this.queries = device.createQuerySet({type: "timestamp", count: 2});
      this.resolve = device.createBuffer({size: 16,
        usage: GPUBufferUsage.QUERY_RESOLVE | GPUBufferUsage.COPY_SRC});
      this.readback = device.createBuffer({size: 16,
        usage: GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST});
    }
  }

  submitted() { return this.device.queue.onSubmittedWorkDone(); }

  buffer(size, usage) {
    return this.device.createBuffer({size, usage: usage | GPUBufferUsage.COPY_DST});
  }

  group(pipeline, uniform, view) {
    return this.device.createBindGroup({layout: pipeline.getBindGroupLayout(0),
      entries: [{binding: 0, resource: {buffer: uniform}}, {binding: 1, resource: view},
                {binding: 2, resource: this.sampler}]});
  }

  texture(id, width, height, x, y, w, h, heap, offset) {
    if (!this.textures.has(id)) {
      const image = this.device.createTexture({size: [width, height], format: "rgba8unorm",
        usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST});
      this.textures.set(id, {image, group: this.group(this.ui, this.screen, image.createView())});
    }
    this.device.queue.writeTexture({texture: this.textures.get(id).image, origin: [x,y]},
      heap, {offset, bytesPerRow: width * 4}, [w,h]);
  }

  release(id) {
    this.textures.get(id)?.image.destroy();
    this.textures.delete(id);
  }

  resize(w, h) {
    this.snapshot?.destroy();
    for (const packet of this.packets) packet.uniform.destroy();
    this.packets = [];
    this.width = w;
    this.height = h;
    const levels = Math.min(6, Math.floor(Math.log2(Math.max(w,h))) + 1);
    this.snapshot = this.device.createTexture({label: "Live backdrop", size: [w,h],
      format: this.format, mipLevelCount: levels, usage: GPUTextureUsage.TEXTURE_BINDING |
        GPUTextureUsage.COPY_DST | GPUTextureUsage.RENDER_ATTACHMENT});
    this.view = this.snapshot.createView();
    this.levels = Array.from({length: levels}, (_, i) =>
      this.snapshot.createView({baseMipLevel: i, mipLevelCount: 1}));
  }

  begin(w, h, sx, sy, vb, ib) {
    if (this.width !== w || this.height !== h) this.resize(w, h);
    for (const [name, size, usage] of [["vertices", vb, GPUBufferUsage.VERTEX],
                                      ["indices", ib, GPUBufferUsage.INDEX]]) {
      if (!this[name] || this[name].size < size) {
        this[name]?.destroy();
        this[name] = this.buffer(Math.max(4096, Math.ceil(size / 4096) * 4096), usage);
      }
    }
    this.device.queue.writeBuffer(this.screen, 0, new Float32Array([sx, sy]));
    this.nextPacket = 0;
    this.target = this.context.getCurrentTexture();
    this.output = this.target.createView();
    this.encoder = this.device.createCommandEncoder();
    this.measure = this.queries && this.readback.mapState === "unmapped";
    this.resume(true);
  }

  resume(first) {
    const desc = {colorAttachments: [{view: this.output, loadOp: first ? "clear" : "load",
      clearValue: [0,0,0,1], storeOp: "store"}]};
    if (first && this.measure)
      desc.timestampWrites = {querySet: this.queries, beginningOfPassWriteIndex: 0};
    this.pass = this.encoder.beginRenderPass(desc);
    this.pass.setPipeline(this.ui);
    this.pass.setVertexBuffer(0, this.vertices);
    this.pass.setIndexBuffer(this.indices, "uint16");
  }

  mesh(heap, v, vp, vn, i, ip, bytes) {
    const q = this.device.queue;
    if (vn) q.writeBuffer(this.vertices, v, heap, vp, vn);
    if (bytes) q.writeBuffer(this.indices, i, heap, ip, (bytes + 3) & ~3);
  }

  draw(id, x, y, w, h, count, first, base) {
    this.pass.setScissorRect(x, y, w, h);
    this.pass.setBindGroup(0, this.textures.get(id).group);
    this.pass.drawIndexed(count, 1, first, base);
  }

  // Queue writes precede submission. Do not alias two different sets of
  // constants inside a frame. Reuse slots in queue order across frames.
  bind(pass, pipeline, view, data) {
    const slot = this.nextPacket++;
    let packet = this.packets[slot];
    if (!packet) {
      packet = this.packets[slot] = {uniform: this.buffer(128, GPUBufferUsage.UNIFORM),
                                    groups: new Map()};
    }
    if (!packet.groups.has(view))
      packet.groups.set(view, this.group(pipeline, packet.uniform, view));
    this.device.queue.writeBuffer(packet.uniform, 0, data);
    pass.setPipeline(pipeline);
    pass.setBindGroup(0, packet.groups.get(view));
  }

  glass(x, y, width, height, data) {
    this.pass.end();
    if (!(data[31] & 4096)) {
      const left = data[24], top = data[25], w = data[26], h = data[27];
      this.encoder.copyTextureToTexture({texture: this.target, origin: [left,top]},
                                        {texture: this.snapshot}, [w,h]);
      let sw = w, sh = h;
      for (let i = 1; i <= data[29]; ++i) {
        const dw = Math.max(1, sw >> 1), dh = Math.max(1, sh >> 1);
        const pass = this.encoder.beginRenderPass({colorAttachments: [
          {view: this.levels[i], loadOp: "clear", clearValue: [0,0,0,1], storeOp: "store"}]});
        const step = new Float32Array([sw / dw / Math.max(1, this.width >> (i - 1)),
                                       sh / dh / Math.max(1, this.height >> (i - 1))]);
        this.bind(pass, this.mip, this.levels[i - 1], step);
        pass.setScissorRect(0, 0, dw, dh);
        pass.draw(3);
        pass.end();
        sw = dw;
        sh = dh;
      }
    }
    this.resume(false);
    this.bind(this.pass, this.glassPipeline, this.view, data);
    this.pass.setScissorRect(x, y, width, height);
    this.pass.draw(3);
    this.pass.setPipeline(this.ui);
  }

  end() {
    this.pass.end();
    if (this.measure) {
      // Timestamp the end of the ordered command stream without blocking it.
      this.encoder.beginRenderPass({colorAttachments: [
        {view: this.output, loadOp: "load", storeOp: "store"}],
        timestampWrites: {querySet: this.queries, endOfPassWriteIndex: 1}}).end();
      this.encoder.resolveQuerySet(this.queries, 0, 2, this.resolve, 0);
      this.encoder.copyBufferToBuffer(this.resolve, 0, this.readback, 0, 16);
    }
    this.device.queue.submit([this.encoder.finish()]);
    if (this.measure) {
      this.readback.mapAsync(GPUMapMode.READ).then(() => {
        const times = new BigUint64Array(this.readback.getMappedRange());
        if (times[1] > times[0]) this.gpuMs = Number(times[1] - times[0]) / 1e6;
        this.readback.unmap();
      }).catch(() => { this.gpuMs = -1; });
    }
  }
}
