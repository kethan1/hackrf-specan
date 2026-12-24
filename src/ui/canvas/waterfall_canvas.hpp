#pragma once

#include <QColor>
#include <cstdint>

#include "display/display_pipeline.hpp"
#include "ui/canvas/level_range.hpp"
#include "ui/canvas/palette.hpp"
#include "ui/canvas/shader_canvas.hpp"

namespace specan::ui {

// Shows the newest row at the top, one row per device-independent pixel.
class WaterfallCanvas final : public ShaderCanvas {
    Q_OBJECT

  public:
    explicit WaterfallCanvas(QWidget* parent = nullptr);

    // The frame has to stay valid until the next call. Null shows nothing.
    void set_frame(const DisplayFrame* frame);
    void set_levels(const LevelRange& levels);
    void set_palette(Palette palette);

  private:
    void prepare(QRhiResourceUpdateBatch& updates) override;
    void forget_textures() override;
    void upload_new_rows(QRhiResourceUpdateBatch& updates);

    const DisplayFrame* frame_ = nullptr;
    LevelRange levels_;
    Palette palette_ = Palette::thermal;

    // What the textures hold.
    std::uint64_t uploaded_rows_ = 0;
    std::uint64_t uploaded_generation_ = 0;
    bool palette_is_uploaded_ = false;
    QColor background_;
};

} // namespace specan::ui
