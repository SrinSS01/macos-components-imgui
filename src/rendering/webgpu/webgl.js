// WebGL 2 consumes the same C++ draw stream and 128-byte material as WebGPU.
// Keep the scene in a texture with logical top at GL row zero so the shared
// material can use gl_FragCoord and texelFetch unchanged. Flip once at present.
const vertex = `#version 300 es
layout(location=0) in vec2 pos;
layout(location=1) in vec2 uv;
layout(location=2) in vec4 color;
uniform vec2 size;
out vec2 coord;
out vec4 tint;
void main() {
  coord = uv;
  tint = color;
  gl_Position = vec4(2.0 * pos / size - 1.0, 0.0, 1.0);
}`;
const fragment = `#version 300 es
precision highp float;
in vec2 coord;
in vec4 tint;
uniform sampler2D image;
out vec4 result;
void main() { result = tint * texture(image, coord); }`;
const triangle = `#version 300 es
void main() {
  vec2 uv = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  gl_Position = vec4(uv * 2.0 - 1.0, 0.0, 1.0);
}`;

function program(gl, vs, fs) {
  const p = gl.createProgram();
  for (const [stage, source] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
    const s = gl.createShader(stage);
    gl.shaderSource(s, source);
    gl.compileShader(s);
    if (!gl.getShaderParameter(s, gl.COMPILE_STATUS))
      throw Error(gl.getShaderInfoLog(s) || 'Shader compilation failed');
    gl.attachShader(p, s);
    gl.deleteShader(s);
  }
  gl.linkProgram(p);
  if (!gl.getProgramParameter(p, gl.LINK_STATUS))
    throw Error(gl.getProgramInfoLog(p) || 'Shader link failed');
  return p;
}

export function createRenderer(canvas, material, fail) {
  const gl = canvas.getContext('webgl2', {alpha:false, depth:false, antialias:false});
  if (!gl || gl.isContextLost())
    throw Error('No working WebGL 2 context. Check browser graphics acceleration.');
  const renderer = new Renderer(gl, material);
  canvas.addEventListener('webglcontextlost', () => fail('WebGL context lost. Reload the page.'));
  return renderer;
}

class Renderer {
  constructor(gl, material) {
    this.gl = gl;
    this.api = 'WebGL 2';
    this.deviceName = gl.getParameter(gl.RENDERER);
    this.gpuMs = -1;
    this.maxDimension = Math.min(gl.getParameter(gl.MAX_TEXTURE_SIZE),
                                 ...gl.getParameter(gl.MAX_VIEWPORT_DIMS));
    this.ui = program(gl, vertex, fragment);
    this.size = gl.getUniformLocation(this.ui, 'size');
    this.material = program(gl, triangle, material);
    this.uniforms = gl.createBuffer();
    gl.bindBufferBase(gl.UNIFORM_BUFFER, 0, this.uniforms);
    gl.bufferData(gl.UNIFORM_BUFFER, 128, gl.DYNAMIC_DRAW);
    gl.uniformBlockBinding(this.material, gl.getUniformBlockIndex(this.material, 'Material'), 0);
    this.textures = new Map();
    this.vb = this.ib = 0;
    this.vertices = gl.createBuffer();
    this.indices = gl.createBuffer();
    this.vao = gl.createVertexArray();
    gl.bindVertexArray(this.vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, this.vertices);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, this.indices);
    for (let i = 0; i < 3; ++i) gl.enableVertexAttribArray(i);
    gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
    gl.disable(gl.DITHER);
  }

  image(w, h, levels = 1) {
    const gl = this.gl;
    const image = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, image);
    gl.texStorage2D(gl.TEXTURE_2D, levels, gl.RGBA8, w, h);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER,
                     levels > 1 ? gl.LINEAR_MIPMAP_LINEAR : gl.LINEAR);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    return image;
  }

  texture(id, width, height, x, y, w, h, heap, offset) {
    const gl = this.gl;
    if (!this.textures.has(id)) this.textures.set(id, this.image(width, height));
    gl.bindTexture(gl.TEXTURE_2D, this.textures.get(id));
    gl.pixelStorei(gl.UNPACK_ROW_LENGTH, width);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, x, y, w, h, gl.RGBA, gl.UNSIGNED_BYTE, heap, offset);
    gl.pixelStorei(gl.UNPACK_ROW_LENGTH, 0);
  }

  release(id) {
    this.gl.deleteTexture(this.textures.get(id));
    this.textures.delete(id);
  }

  resize(w, h) {
    const gl = this.gl;
    const target = (image, level) => {
      const fb = gl.createFramebuffer();
      gl.bindFramebuffer(gl.FRAMEBUFFER, fb);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, image, level);
      if (gl.checkFramebufferStatus(gl.FRAMEBUFFER) !== gl.FRAMEBUFFER_COMPLETE)
        throw Error('WebGL framebuffer unavailable at ' + w + ' × ' + h);
      return fb;
    };
    if (this.scene) {
      for (const fb of [this.scene, ...this.mips]) gl.deleteFramebuffer(fb);
      gl.deleteTexture(this.color);
      gl.deleteTexture(this.snapshot);
    }
    this.width = w;
    this.height = h;
    const levels = Math.min(6, 1 + Math.floor(Math.log2(Math.max(w, h))));
    this.color = this.image(w, h);
    this.scene = target(this.color, 0);
    this.snapshot = this.image(w, h, levels);
    this.mips = Array.from({length:levels}, (_, i) => target(this.snapshot, i));
  }

  begin(w, h, sx, sy, vb, ib) {
    const gl = this.gl;
    if (w !== this.width || h !== this.height) this.resize(w, h);
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.scene);
    gl.viewport(0, 0, w, h);
    gl.disable(gl.SCISSOR_TEST);
    gl.clearColor(0, 0, 0, 1);
    gl.clear(gl.COLOR_BUFFER_BIT);
    gl.enable(gl.SCISSOR_TEST);
    gl.enable(gl.BLEND);
    gl.useProgram(this.ui);
    gl.uniform2f(this.size, sx, sy);
    gl.bindVertexArray(this.vao);
    if (this.vb < vb) {
      this.vb = Math.ceil(vb / 4096) * 4096;
      gl.bufferData(gl.ARRAY_BUFFER, this.vb, gl.STREAM_DRAW);
    }
    if (this.ib < ib) {
      this.ib = Math.ceil(ib / 4096) * 4096;
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, this.ib, gl.STREAM_DRAW);
    }
    this.base = -1;
  }

  mesh(heap, v, vp, vn, i, ip, bytes) {
    const gl = this.gl;
    if (vn) gl.bufferSubData(gl.ARRAY_BUFFER, v, heap, vp, vn);
    if (bytes) gl.bufferSubData(gl.ELEMENT_ARRAY_BUFFER, i, heap, ip, bytes);
  }

  draw(id, x, y, w, h, count, first, base) {
    const gl = this.gl;
    if (base !== this.base) {
      this.base = base;
      gl.vertexAttribPointer(0, 2, gl.FLOAT, false, 20, base * 20);
      gl.vertexAttribPointer(1, 2, gl.FLOAT, false, 20, base * 20 + 8);
      gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 20, base * 20 + 16);
    }
    gl.bindTexture(gl.TEXTURE_2D, this.textures.get(id));
    gl.scissor(x, y, w, h);
    gl.drawElements(gl.TRIANGLES, count, gl.UNSIGNED_SHORT, first * 2);
  }

  glass(x, y, width, height, data) {
    const gl = this.gl;
    gl.disable(gl.SCISSOR_TEST);
    gl.disable(gl.BLEND);
    let left = data[24], top = data[25], w = data[26], h = data[27];
    const restore = (data[31] & 4096) !== 0;
    for (let i = 0; !restore && i <= data[29]; ++i) {
      const dw = i ? Math.max(1, w >> 1) : w;
      const dh = i ? Math.max(1, h >> 1) : h;
      gl.bindFramebuffer(gl.READ_FRAMEBUFFER, i ? this.mips[i - 1] : this.scene);
      gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, this.mips[i]);
      gl.blitFramebuffer(left, top, left + w, top + h, 0, 0, dw, dh, gl.COLOR_BUFFER_BIT, gl.LINEAR);
      left = top = 0;
      w = dw;
      h = dh;
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.scene);
    gl.bindVertexArray(null);
    gl.useProgram(this.material);
    gl.bufferSubData(gl.UNIFORM_BUFFER, 0, data);
    gl.bindTexture(gl.TEXTURE_2D, this.snapshot);
    gl.enable(gl.SCISSOR_TEST);
    gl.scissor(x, y, width, height);
    if (restore) gl.enable(gl.BLEND);
    gl.drawArrays(gl.TRIANGLES, 0, 3);
    gl.enable(gl.BLEND);
    gl.useProgram(this.ui);
    gl.bindVertexArray(this.vao);
  }

  end() {
    const gl = this.gl;
    gl.disable(gl.SCISSOR_TEST);
    gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, null);
    gl.blitFramebuffer(0, 0, this.width, this.height, 0, this.height, this.width, 0,
                       gl.COLOR_BUFFER_BIT, gl.NEAREST);
  }
}
