#version 450
layout(push_constant) uniform Window { vec2 size; float radius; } window;
layout(location = 0) out vec2 distanceToCenter;

void main() {
    // One quad per corner, including the outer half pixel of the AA ramp.
    vec2 corner = vec2(gl_InstanceIndex & 1, gl_InstanceIndex >> 1);
    vec2 uv = vec2(gl_VertexIndex & 1, gl_VertexIndex >> 1);
    vec2 offset = uv * (window.radius + 1.0);
    vec2 pixel = mix(offset, window.size - offset, corner);
    distanceToCenter = vec2(window.radius) - offset;
    gl_Position = vec4(2.0 * pixel / window.size - 1.0, 0.0, 1.0);
}
