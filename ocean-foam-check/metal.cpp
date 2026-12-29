#include "WickedEngine.h"
#include "wiShaderCompiler.h"
#include "wiGraphicsDevice_Metal.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;
using namespace wi::graphics;
using namespace wi::shadercompiler;

static std::string read_source(const fs::path& path)
{
    std::ifstream in(path);
    if (!in) throw std::runtime_error(path.string());
    return {std::istreambuf_iterator<char>(in), {}};
}

static std::string extract(const std::string& src, const std::string& start, const std::string& end)
{
    size_t pos = src.find(start);
    size_t stop = src.find(end, pos);
    if (pos == std::string::npos || stop == std::string::npos) throw std::runtime_error("missing shader block");
    return src.substr(pos, stop - pos);
}

static bool load(Shader& shader, ShaderStage stage, const fs::path& src, const fs::path& dir)
{
    CompilerInput input;
    input.format = ShaderFormat::METAL;
    input.stage = stage;
    input.shadersourcefilename = src.string();
    input.include_directories.push_back(dir.string() + "/");
    CompilerOutput result;
    Compile(input, result);
    if (!result.error_message.empty()) std::cerr << result.error_message << std::endl;
    return result.IsValid() && GetDevice()->CreateShader(stage, result.shaderdata, result.shadersize, &shader);
}

static int sweep(const fs::path& dir, const fs::path& dst, const std::string& ocean)
{
    auto* device = GetDevice();
    // Fix the final mask and vary refraction, depth, water color and lighting.
    const auto blend = extract(ocean, "foam = saturate(foam);", "\n\t}\n#endif");
    std::ofstream cs(dst / "foamCS.hlsl");
    cs << R"(
#define WATER
#include "lightingHF.hlsli"
RWStructuredBuffer<float4> results : register(u0);
[numthreads(8,8,1)]
void main(uint3 p : SV_DispatchThreadID)
{
    if (p.x > 256 || p.y > 256) return;
    Surface surface;
    surface.init();
    surface.F = 0;
    surface.albedo = (p.z & 1) ? half3(0,0,1) : half3(1,0,0);
    surface.refraction = float4(0.125, 0.25, 0.375, float(p.y) / 256);
    float foam = float(p.x) / 256;
    float water_depth_diff = (p.z < 2) ? 100 : (p.z < 4 ? 0.1875 : 0);
    Lighting lighting;
    lighting.create(PI, 0, 0, 0);
    half4 color = 0;
)" << blend << R"(
    ApplyLighting(surface, lighting, color);
    results[(p.z * 257 + p.y) * 257 + p.x] = float4(color.rgb, surface.refraction.a);
}
)";
    cs.close();
    Shader shader;
    if (!load(shader, ShaderStage::CS, dst / "foamCS.hlsl", dir)) return 4;

    GPUBuffer output, download;
    GPUBufferDesc desc;
    desc.stride = 4 * sizeof(float);
    desc.size = 257 * 257 * 6 * desc.stride;
    desc.bind_flags = BindFlag::UNORDERED_ACCESS;
    desc.misc_flags = ResourceMiscFlag::BUFFER_STRUCTURED;
    if (!device->CreateBuffer(&desc, nullptr, &output)) return 5;
    desc = {};
    desc.size = output.desc.size;
    desc.usage = Usage::READBACK;
    if (!device->CreateBuffer(&desc, nullptr, &download)) return 6;
    for (bool unlit : {false, true})
    {
        FrameCB frame = {};
        frame.options = unlit ? OPTION_BIT_FORCE_UNLIT : 0;
        auto cmd = device->BeginCommandList();
        device->BindComputeShader(&shader, cmd);
        device->BindDynamicConstantBuffer(frame, CBSLOT_RENDERER_FRAME, cmd);
        device->BindUAV(&output, 0, cmd);
        device->Dispatch(33, 33, 6, cmd);
        device->Barrier(GPUBarrier::Memory(&output), cmd);
        device->CopyResource(&download, &output, cmd);
        device->SubmitCommandLists();
        device->WaitForGPU();
        if (!download.mapped_data || download.mapped_size < desc.size) return 7;
        std::ofstream raw(dst / (unlit ? "unlit.bin" : "lit.bin"), std::ios::binary);
        raw.write(static_cast<const char*>(download.mapped_data), desc.size);
        if (!raw) return 8;
    }
    return 0;
}

static int render(const fs::path& dir, const fs::path& dst, const std::string& ocean)
{
    auto* device = GetDevice();
    // Run the ocean shader's own time-dependent mask on two identical strips of synthetic coast.
    const auto foam = extract(ocean, "float foam_shore =", "\n\t}\n#endif");
    std::ofstream ps(dst / "shorePS.hlsl");
    ps << R"(
#define WATER
#include "lightingHF.hlsli"
float4 main(float4 pos : SV_Position) : SV_TARGET
{
    float2 uv = (float2(uint(pos.x) % 384, uint(pos.y)) + 0.5) / float2(384,224);
    float time = GetTime();
    float2 p = uv * float2(11,6);
    float s = .065 * noise_simplex_2D(float2(p.x * 0.4, 0)) + .03 * sin(p.x*.9 + time);
    float distance = 1 - uv.y + s;
    float water_depth_diff = max(0., distance * 2.85);
    float water_depth = water_depth_diff + 0.04;
    float gradient_fade = 0;
    half4 gradient = 0;
    gradient.a = .93 * smoothstep(0.26, 0.94, 0.5 + 0.5 * sin(3.7*p.y + sin(1.6*p.x) + 2.*time));
    float3 sand = float3(.83,.71,.52) * (.95 + .05 * noise_simplex_2D(p * 7));
    float3 sea = lerp(sand, float3(.025,.29,.32), saturate(distance*1.25));
    Surface surface;
    surface.init();
    surface.F = 0.02;
    surface.albedo = pos.x < 384 ? half3(1,0,0) : half3(0,0,1);
    surface.P = float3(p.x,0,p.y);
    surface.refraction = float4(sea,1);
    Lighting lighting;
    lighting.create(PI * 1.38, 0.01, 0, 0);
    half4 color = 0;
)" << foam << R"(
    ApplyLighting(surface, lighting, color);
    return float4(color.rgb, foam);
}
)";
    ps.close();

    Shader vs, ps_shader;
    if (!load(vs, ShaderStage::VS, dir / "screenVS.hlsl", dir)) return 3;
    if (!load(ps_shader, ShaderStage::PS, dst / "shorePS.hlsl", dir)) return 4;

    TextureDesc desc;
    desc.format = Format::R16G16B16A16_FLOAT;
    desc.width = 768;
    desc.height = 224;
    desc.bind_flags = BindFlag::RENDER_TARGET | BindFlag::SHADER_RESOURCE;
    Texture target;
    if (!device->CreateTexture(&desc, nullptr, &target)) return 5;
    RasterizerState rs;
    DepthStencilState dss;
    BlendState bs;
    PipelineStateDesc pipeline;
    pipeline.vs = &vs;
    pipeline.ps = &ps_shader;
    pipeline.rs = &rs;
    pipeline.bs = &bs;
    pipeline.dss = &dss;
    PipelineState pso;
    if (!device->CreatePipelineState(&pipeline, &pso)) return 6;
    Viewport view;
    view.width = float(desc.width);
    view.height = float(desc.height);
    std::ofstream raw(dst / "motion.bin", std::ios::binary);
    for (int i = 0; i < 32; ++i)
    {
        FrameCB frame = {};
        frame.time = i / 12.f;
        auto cmd = device->BeginCommandList();
        device->RenderPassBegin(&target, cmd);
        device->BindViewports(1, &view, cmd);
        device->BindPipelineState(&pso, cmd);
        device->BindDynamicConstantBuffer(frame, CBSLOT_RENDERER_FRAME, cmd);
        device->Draw(3, 0, cmd);
        device->RenderPassEnd(cmd);
        device->SubmitCommandLists();
        wi::vector<uint8_t> bytes;
        if (!wi::helper::saveTextureToMemory(target, bytes) || bytes.size() != 8 * desc.width * desc.height) return 7;
        raw.write(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        if (!raw) return 8;
    }
    return 0;
}

int main(int argc, char** argv)
{
    if (argc != 3) return 2;
    auto pool = NS::TransferPtr(NS::AutoreleasePool::alloc()->init());
    auto metal = std::make_unique<GraphicsDevice_Metal>();
    GetDevice() = metal.get();
    wi::jobsystem::Initialize(2);
    const fs::path dir = fs::canonical(argv[1]);
    const fs::path dst = fs::canonical(argv[2]);
    const auto ocean = read_source(dst / "oceanSurfacePS.hlsl");
    int code = sweep(dir, dst, ocean);
    if (code == 0) code = render(dir, dst, ocean);
    wi::jobsystem::ShutDown();
    GetDevice() = nullptr;
    return code;
}
