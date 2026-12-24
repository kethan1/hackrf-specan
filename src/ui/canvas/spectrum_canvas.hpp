#pragma once

#include "display/display_pipeline.hpp"
#include "ui/canvas/level_range.hpp"
#include "ui/canvas/shader_canvas.hpp"

namespace specan::ui {

class SpectrumCanvas final : public ShaderCanvas {
    Q_OBJECT

  public:
    explicit SpectrumCanvas(QWidget* parent = nullptr);

    // The frame has to stay valid until the next call. Null shows nothing.
    void set_frame(const DisplayFrame* frame);
    void set_levels(const LevelRange& levels);

  private:
    void prepare(QRhiResourceUpdateBatch& updates) override;
    void forget_textures() override;
    void upload_traces(QRhiResourceUpdateBatch& updates);

    const DisplayFrame* frame_ = nullptr;
    bool frame_is_uploaded_ = false;
    int columns_ = 0;
    LevelRange levels_;
};

} // namespace specan::ui
