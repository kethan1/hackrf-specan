#version 440

layout(location = 0) out vec2 position; // 0 to 1, upwards

layout(std140, binding = 0) uniform Clip {
    mat4 correction;
};

void main() {
    // One triangle that covers the whole canvas.
    position = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    gl_Position = correction * vec4(position * 2.0 - 1.0, 0.0, 1.0);
}
