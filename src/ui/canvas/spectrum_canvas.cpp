#include "ui/canvas/spectrum_canvas.hpp"

#include <algorithm>
#include <array>

#include "ui/canvas/palette.hpp"

namespace specan::ui {
namespace {

constexpr float LINE_WIDTH = 1.2F;
constexpr float FILL_OPACITY = 0.22F;

using Vector4 = std::array<float, 4>;

// Mirrors the block in spectrum.frag.
struct alignas(16) Uniforms {
    Vector4 background;
    std::array<Vector4, TRACE_KINDS> colors;
    std::array<float, 2> size;
    float bottom_db;
    float top_db;
    float line_width;
    float fill;
    std::int32_t columns;
};

Vector4 to_vector(const QColor& color, float alpha = 1.0F) {
    return {color.redF(), color.greenF(), color.blueF(), alpha};
}

} // namespace

SpectrumCanvas::SpectrumCanvas(QWidget* parent)
    : ShaderCanvas("spectrum.frag", {QRhiTexture::R32F}, sizeof(Uniforms), parent) {}

void SpectrumCanvas::set_frame(const DisplayFrame* frame) {
    frame_ = frame;
    frame_is_uploaded_ = false;
    update();
}

void SpectrumCanvas::set_levels(const LevelRange& levels) {
    levels_ = levels;
    update();
}

void SpectrumCanvas::forget_textures() {
    frame_is_uploaded_ = false;
    columns_ = 0;
}

void SpectrumCanvas::prepare(QRhiResourceUpdateBatch& updates) {
    if (frame_ != nullptr && !frame_is_uploaded_) {
        upload_traces(updates);
        frame_is_uploaded_ = true;
    }

    const QSize size = renderTarget()->pixelSize();
    Uniforms uniforms{
        .background = to_vector(colors::PLOT_BACKGROUND),
        .colors = {},
        .size = {static_cast<float>(size.width()), static_cast<float>(size.height())},
        .bottom_db = static_cast<float>(levels_.bottom_db),
        .top_db = static_cast<float>(levels_.top_db),
        .line_width = LINE_WIDTH * static_cast<float>(devicePixelRatioF()),
        .fill = FILL_OPACITY,
        .columns = columns_,
    };
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        const bool visible = frame_ != nullptr && columns_ > 0 && !frame_->traces[n].empty();
        uniforms.colors[n] =
            to_vector(colors::trace(static_cast<TraceKind>(n)), visible ? 1.0F : 0.0F);
    }
    upload_uniforms(updates, &uniforms);
}

void SpectrumCanvas::upload_traces(QRhiResourceUpdateBatch& updates) {
    columns_ = static_cast<int>(frame_->viewport.columns);
    resize_texture(0, QSize(columns_, static_cast<int>(TRACE_KINDS)));

    std::vector<QRhiTextureUploadEntry> uploads;
    for (std::size_t n = 0; n < TRACE_KINDS; ++n) {
        const DisplayFrame::Trace& trace = frame_->traces[n];
        if (trace.empty()) {
            continue;
        }
        QRhiTextureSubresourceUploadDescription upload(
            trace.data(), static_cast<quint32>(trace.size() * sizeof(float)));
        upload.setSourceSize(QSize(columns_, 1));
        upload.setDestinationTopLeft(QPoint(0, static_cast<int>(n)));
        uploads.emplace_back(0, 0, upload);
    }

    QRhiTextureUploadDescription description;
    description.setEntries(uploads.begin(), uploads.end());
    updates.uploadTexture(&texture(0), description);
}

} // namespace specan::ui
