#include "ui/canvas/shader_canvas.hpp"

#include <QFile>
#include <utility>

namespace specan::ui {
namespace {

constexpr quint32 MATRIX_BYTES = 64;
constexpr int FIRST_TEXTURE_BINDING = 2;

QShader load_shader(const QString& name) {
    QFile file(":/shaders/" + name + ".qsb");
    if (!file.open(QIODevice::ReadOnly)) {
        qFatal("The shader %s is missing from the program", qPrintable(name));
    }
    return QShader::fromSerialized(file.readAll());
}

} // namespace

ShaderCanvas::ShaderCanvas(const QString& fragment_shader,
                           std::vector<QRhiTexture::Format> texture_formats, quint32 uniform_bytes,
                           QWidget* parent)
    : QRhiWidget(parent), fragment_shader_(fragment_shader),
      texture_formats_(std::move(texture_formats)), uniform_bytes_(uniform_bytes) {}

ShaderCanvas::~ShaderCanvas() = default;

void ShaderCanvas::initialize(QRhiCommandBuffer* commands) {
    if (rhi_ == rhi()) {
        return;
    }
    releaseResources();
    rhi_ = rhi();
    create_pipeline();

    QRhiResourceUpdateBatch* updates = rhi_->nextResourceUpdateBatch();
    updates->uploadStaticBuffer(clip_buffer_.get(), rhi_->clipSpaceCorrMatrix().constData());
    commands->resourceUpdate(updates);
}

void ShaderCanvas::create_pipeline() {
    clip_buffer_.reset(
        rhi_->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::UniformBuffer, MATRIX_BYTES));
    clip_buffer_->create();
    uniform_buffer_.reset(
        rhi_->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, uniform_bytes_));
    uniform_buffer_->create();
    sampler_.reset(rhi_->newSampler(QRhiSampler::Nearest, QRhiSampler::Nearest, QRhiSampler::None,
                                    QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
    sampler_->create();

    using Binding = QRhiShaderResourceBinding;
    std::vector<Binding> bindings{
        Binding::uniformBuffer(0, Binding::VertexStage, clip_buffer_.get()),
        Binding::uniformBuffer(1, Binding::FragmentStage, uniform_buffer_.get()),
    };
    for (const QRhiTexture::Format format : texture_formats_) {
        textures_.emplace_back(rhi_->newTexture(format, QSize(1, 1)))->create();
        bindings.push_back(Binding::sampledTexture(
            FIRST_TEXTURE_BINDING + static_cast<int>(textures_.size()) - 1, Binding::FragmentStage,
            textures_.back().get(), sampler_.get()));
    }
    bindings_.reset(rhi_->newShaderResourceBindings());
    bindings_->setBindings(bindings.begin(), bindings.end());
    bindings_->create();

    pipeline_.reset(rhi_->newGraphicsPipeline());
    pipeline_->setShaderStages({
        {QRhiShaderStage::Vertex, load_shader("canvas.vert")},
        {QRhiShaderStage::Fragment, load_shader(fragment_shader_)},
    });
    pipeline_->setVertexInputLayout({});
    pipeline_->setShaderResourceBindings(bindings_.get());
    pipeline_->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    pipeline_->create();
}

void ShaderCanvas::render(QRhiCommandBuffer* commands) {
    QRhiResourceUpdateBatch* updates = rhi_->nextResourceUpdateBatch();
    prepare(*updates);

    const QSize size = renderTarget()->pixelSize();
    commands->beginPass(renderTarget(), Qt::black, {1.0F, 0}, updates);
    commands->setGraphicsPipeline(pipeline_.get());
    commands->setViewport(
        {0, 0, static_cast<float>(size.width()), static_cast<float>(size.height())});
    commands->setShaderResources();
    commands->draw(3);
    commands->endPass();
}

void ShaderCanvas::releaseResources() {
    pipeline_.reset();
    bindings_.reset();
    textures_.clear();
    sampler_.reset();
    uniform_buffer_.reset();
    clip_buffer_.reset();
    rhi_ = nullptr;
    forget_textures();
}

void ShaderCanvas::resize_texture(std::size_t index, QSize size) {
    if (textures_[index]->pixelSize() != size) {
        textures_[index]->setPixelSize(size);
        textures_[index]->create();
    }
}

void ShaderCanvas::upload_uniforms(QRhiResourceUpdateBatch& updates, const void* uniforms) {
    updates.updateDynamicBuffer(uniform_buffer_.get(), 0, uniform_bytes_, uniforms);
}

} // namespace specan::ui
