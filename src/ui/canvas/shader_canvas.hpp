#pragma once

#include <rhi/qrhi.h>

#include <QRhiWidget>
#include <QString>
#include <memory>
#include <vector>

namespace specan::ui {

// A widget whose pixels are computed by a fragment shader from textures and a block of uniforms.
class ShaderCanvas : public QRhiWidget {
    Q_OBJECT

  public:
    ShaderCanvas(const QString& fragment_shader, std::vector<QRhiTexture::Format> texture_formats,
                 quint32 uniform_bytes, QWidget* parent = nullptr);
    ~ShaderCanvas() override;

  protected:
    // Uploads whatever has changed since the last frame. All textures are empty after a new start.
    virtual void prepare(QRhiResourceUpdateBatch& updates) = 0;
    // The contents of the textures are gone, for example because the window moved to another GPU.
    virtual void forget_textures() = 0;

    [[nodiscard]] QRhiTexture& texture(std::size_t index) const {
        return *textures_[index];
    }
    void resize_texture(std::size_t index, QSize size);
    void upload_uniforms(QRhiResourceUpdateBatch& updates, const void* uniforms);

    void initialize(QRhiCommandBuffer* commands) final;
    void render(QRhiCommandBuffer* commands) final;
    void releaseResources() final;

  private:
    void create_pipeline();

    QString fragment_shader_;
    std::vector<QRhiTexture::Format> texture_formats_;
    quint32 uniform_bytes_;

    QRhi* rhi_ = nullptr;
    std::unique_ptr<QRhiBuffer> clip_buffer_;
    std::unique_ptr<QRhiBuffer> uniform_buffer_;
    std::unique_ptr<QRhiSampler> sampler_;
    std::vector<std::unique_ptr<QRhiTexture>> textures_;
    std::unique_ptr<QRhiShaderResourceBindings> bindings_;
    std::unique_ptr<QRhiGraphicsPipeline> pipeline_;
};

} // namespace specan::ui
