#version 440

const int TRACES = 4;
const int LIVE = 0;

layout(location = 0) in vec2 position;
layout(location = 0) out vec4 fragment;

layout(std140, binding = 1) uniform Spectrum {
    vec4 background;
    vec4 colors[TRACES]; // an alpha of zero hides the trace
    vec2 size;           // in pixels
    float bottom_db;
    float top_db;
    float line_width;
    float fill;
    int columns;
};

// One row per trace with the level of each column.
layout(binding = 2) uniform sampler2D levels;

float height_of(int column, int trace) {
    float level = texelFetch(levels, ivec2(clamp(column, 0, columns - 1), trace), 0).r;
    return (level - bottom_db) / (top_db - bottom_db) * size.y;
}

void main() {
    int column = clamp(int(position.x * float(columns)), 0, columns - 1);
    float y = position.y * size.y;
    vec3 color = background.rgb;

    for (int trace = TRACES - 1; trace >= 0; --trace) {
        if (colors[trace].a == 0.0) {
            continue;
        }
        // The line runs halfway to the neighbors, where their columns take over.
        float middle = height_of(column, trace);
        float left = 0.5 * (middle + height_of(column - 1, trace));
        float right = 0.5 * (middle + height_of(column + 1, trace));
        float low = min(middle, min(left, right));
        float high = max(middle, max(left, right));

        if (trace == LIVE && y < middle) {
            color = mix(color, colors[trace].rgb, fill * y / middle);
        }
        float distance = max(max(low - y, y - high), 0.0);
        float coverage = clamp(0.5 * (line_width + 1.0) - distance, 0.0, 1.0);
        color = mix(color, colors[trace].rgb, colors[trace].a * coverage);
    }
    fragment = vec4(color, 1.0);
}
