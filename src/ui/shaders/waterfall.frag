#version 440

const float LEVELS = 255.0;
const float DB_PER_LEVEL = 0.5;

layout(location = 0) in vec2 position;
layout(location = 0) out vec4 fragment;

layout(std140, binding = 1) uniform Waterfall {
    vec4 background;
    float bottom_db;
    float top_db;
    int columns;
    int visible_rows;
    int stored_rows;
    int newest_row;
    int history_rows;
};

// A ring of rows. Scrolling only moves `newest_row`.
layout(binding = 2) uniform sampler2D history;
layout(binding = 3) uniform sampler2D palette;

void main() {
    int column = clamp(int(position.x * float(columns)), 0, columns - 1);
    int age = int((1.0 - position.y) * float(visible_rows));
    if (age >= stored_rows) {
        fragment = background;
        return;
    }

    int row = (newest_row - age + history_rows) % history_rows;
    float level = texelFetch(history, ivec2(column, row), 0).r * LEVELS;
    float decibels = (level - LEVELS) * DB_PER_LEVEL;
    float shade = clamp((decibels - bottom_db) / (top_db - bottom_db), 0.0, 1.0);

    float palette_size = float(textureSize(palette, 0).x);
    float texel = (shade * (palette_size - 1.0) + 0.5) / palette_size;
    fragment = texture(palette, vec2(texel, 0.5));
}
