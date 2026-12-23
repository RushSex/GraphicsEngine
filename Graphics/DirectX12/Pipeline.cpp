#include "Graphics/DirectX12/RendererImpl.hpp"
#include "Graphics/DirectX12/Shader.hpp"
#ifdef GE_EMBED_DXIL
#include "VSProgram.hpp"
#include "PSProgram.hpp"
#endif
#include <utility>

namespace ge::dx12 {
void Renderer::Impl::createPipeline() {
    D3D12_ROOT_PARAMETER params[2]{};
    auto& param = params[0];
    param.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    // Both VS and PS read View at b0.
    param.Constants = {.ShaderRegister = 0,
                       .RegisterSpace = 0,
                       .Num32BitValues = static_cast<UINT>(sizeof(View) / sizeof(UINT))};
    param.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    D3D12_ROOT_SIGNATURE_DESC signature{};
    D3D12_DESCRIPTOR_RANGE range{.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV,
                                 .NumDescriptors = std::to_underlying(Slot::count),
                                 .BaseShaderRegister = 0,
                                 .RegisterSpace = 0,
                                 .OffsetInDescriptorsFromTableStart = 0};
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable = {.NumDescriptorRanges = 1, .pDescriptorRanges = &range};
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    signature.NumParameters = 2;
    signature.pParameters = params;
    D3D12_STATIC_SAMPLER_DESC samplers[2]{};
    for (UINT n = 0; n < 2; n++) {
        auto& sampler = samplers[n];
        sampler.Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        sampler.AddressU = sampler.AddressV = sampler.AddressW =
            n ? D3D12_TEXTURE_ADDRESS_MODE_CLAMP : D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        sampler.MaxAnisotropy = 1;
        sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        sampler.ShaderRegister = n;
        sampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    }
    signature.NumStaticSamplers = 2;
    signature.pStaticSamplers = samplers;
    signature.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    ComPtr<ID3DBlob> blob;
    ComPtr<ID3DBlob> errors;
    auto hr = D3D12SerializeRootSignature(&signature, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors);
    checkResult("D3D12SerializeRootSignature", hr, errors.Get());
    checkResult(
        "CreateRootSignature",
        device->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&root)));
    auto compile = [](const char* entry, const char* profile) {
        ComPtr<ID3DBlob> code;
        ComPtr<ID3DBlob> log;
        const auto shader = shaderSource();
        const HRESULT result = D3DCompile(shader.data(),
                                          shader.size(),
                                          "Hex.hlsl",
                                          nullptr,
                                          nullptr,
                                          entry,
                                          profile,
                                          D3DCOMPILE_OPTIMIZATION_LEVEL3,
                                          0,
                                          &code,
                                          &log);
        checkResult(entry, result, log.Get());
        return code;
    };
    D3D12_INPUT_ELEMENT_DESC layout[] = {{.SemanticName = "POSITION",
                                          .SemanticIndex = 0,
                                          .Format = DXGI_FORMAT_R32G32B32_FLOAT,
                                          .InputSlot = 0,
                                          .AlignedByteOffset = 0,
                                          .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
                                          .InstanceDataStepRate = 0},
                                         {.SemanticName = "COLOR",
                                          .SemanticIndex = 0,
                                          .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
                                          .InputSlot = 0,
                                          .AlignedByteOffset = 12,
                                          .InputSlotClass = D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
                                          .InstanceDataStepRate = 0}};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC d{};
    d.pRootSignature = root.Get();
#ifdef GE_EMBED_DXIL
    D3D12_FEATURE_DATA_SHADER_MODEL capability{D3D_SHADER_MODEL_6_0};
    if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &capability, sizeof(capability))) &&
        capability.HighestShaderModel >= D3D_SHADER_MODEL_6_0) {
        diagnostics::log("Embedded DXIL 6.0");
        d.VS = {VSProgram, sizeof(VSProgram)};
        d.PS = {PSProgram, sizeof(PSProgram)};
    }
#endif
    d.InputLayout = {.pInputElementDescs = layout, .NumElements = 2};
    d.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    d.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    d.RasterizerState.DepthClipEnable = TRUE;
    auto& targetBlend = d.BlendState.RenderTarget[0];
    targetBlend.SrcBlend = targetBlend.SrcBlendAlpha = D3D12_BLEND_ONE;
    targetBlend.DestBlend = targetBlend.DestBlendAlpha = D3D12_BLEND_ZERO;
    targetBlend.BlendOp = targetBlend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    targetBlend.LogicOp = D3D12_LOGIC_OP_NOOP;
    targetBlend.BlendEnable = FALSE; // PS composites against the captured terrain.
    targetBlend.SrcBlend = D3D12_BLEND_SRC_ALPHA;
    targetBlend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    targetBlend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    auto& stencil = d.DepthStencilState;
    stencil.StencilReadMask = stencil.StencilWriteMask = 0xff;
    stencil.FrontFace = {.StencilFailOp = D3D12_STENCIL_OP_KEEP,
                         .StencilDepthFailOp = D3D12_STENCIL_OP_KEEP,
                         .StencilPassOp = D3D12_STENCIL_OP_KEEP,
                         .StencilFunc = D3D12_COMPARISON_FUNC_ALWAYS};
    stencil.BackFace = stencil.FrontFace;
    d.DepthStencilState.DepthEnable = TRUE;
    d.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
    d.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
    d.SampleMask = UINT_MAX;
    d.SampleDesc.Count = 1;
    d.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    d.NumRenderTargets = 1;
    d.RTVFormats[0] = format;
    d.DSVFormat = DXGI_FORMAT_D32_FLOAT;
    const auto create = [&] {
        checkResult("CreateGraphicsPipelineState",
                    device->CreateGraphicsPipelineState(&d, IID_PPV_ARGS(&pipeline)));
    };
    if (!d.VS.pShaderBytecode) {
        diagnostics::log("Compiling shader model 5.1");
        const auto vs = compile("VS", "vs_5_1");
        const auto ps = compile("PS", "ps_5_1");
        d.VS = {.pShaderBytecode = vs->GetBufferPointer(), .BytecodeLength = vs->GetBufferSize()};
        d.PS = {.pShaderBytecode = ps->GetBufferPointer(), .BytecodeLength = ps->GetBufferSize()};
        create();
        return;
    }
    create();
}
} // namespace ge::dx12
