#version 450
layout(push_constant) uniform Window { vec2 size; float radius; } window;
layout(location = 0) in vec2 distanceToCenter;
layout(location = 0) out vec4 mask;

void main() {
    float distance = length(max(distanceToCenter, vec2(0.0)));
    mask = vec4(0.0, 0.0, 0.0, clamp(window.radius + 0.5 - distance, 0.0, 1.0));
}
