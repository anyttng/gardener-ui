#include "ItemPicture.h"

#include "Png.h"

#include <REX/W32/Bridge.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

namespace
{
	constexpr std::uint32_t kSize = 256;
	constexpr std::uint32_t kSamples = 3;  // per side: the picture is drawn larger and averaged down
	constexpr std::uint32_t kDrawSize = kSize * kSamples;
	constexpr float         kFill = 0.94f;  // part of the picture the model takes

	constexpr auto kShader = R"(
cbuffer Mesh : register(b0)
{
	float4 toClip[3];
	float4 toView[3];
	float  alphaThreshold;
};

Texture2D    diffuse : register(t0);
SamplerState wrap : register(s0);

struct Vertex
{
	float4 clip : SV_Position;
	float2 uv : TEXCOORD0;
	float3 normal : NORMAL;
};

Vertex VS(float3 position : POSITION, float2 uv : TEXCOORD0, float4 normal : NORMAL)
{
	float4 p = float4(position, 1);
	float3 n = normal.xyz * 2 - 1;

	Vertex output;
	output.clip = float4(dot(toClip[0], p), dot(toClip[1], p), dot(toClip[2], p), 1);
	output.uv = uv;
	output.normal = float3(dot(toView[0].xyz, n), dot(toView[1].xyz, n), dot(toView[2].xyz, n));
	return output;
}

float4 PS(Vertex input) : SV_Target
{
	float4 color = diffuse.Sample(wrap, input.uv);
	clip(color.a - alphaThreshold);

	float3 normal = normalize(input.normal);
	normal *= normal.z < 0 ? -1 : 1;  // leaves are seen from both sides
	float key = saturate(dot(normal, normalize(float3(-0.5, 0.7, 0.6))));
	return float4(saturate(color.rgb * (0.65 + 0.85 * key)), 1);
}
)"sv;

	struct MeshConstants
	{
		DirectX::XMFLOAT4 toClip[3];
		DirectX::XMFLOAT4 toView[3];
		float             alphaThreshold;
		float             padding[3];
	};

	struct Mesh
	{
		RE::NiTransform            world;
		RE::BSGraphics::TriShape*  buffers;
		ID3D11ShaderResourceView*  texture;
		std::uint32_t              triangles;
		std::uint32_t              vertices;
		float                      alphaThreshold;
	};

	struct View
	{
		RE::NiPoint3 right;
		RE::NiPoint3 up;
		RE::NiPoint3 forward;
		RE::NiPoint3 center;  // along the three axes above
		float        scale;
		float        depth;
	};

	struct Pipeline
	{
		ComPtr<ID3DBlob>               vertexCode;
		ComPtr<ID3D11VertexShader>     vertexShader;
		ComPtr<ID3D11PixelShader>      pixelShader;
		ComPtr<ID3D11SamplerState>     sampler;
		ComPtr<ID3D11RasterizerState>  rasterizer;
		ComPtr<ID3D11Texture2D>        color;
		ComPtr<ID3D11RenderTargetView> colorView;
		ComPtr<ID3D11DepthStencilView> depthView;
		ComPtr<ID3D11Texture2D>        readback;
	};

	std::uint32_t Stride(RE::BSGraphics::VertexDesc a_desc)
	{
		return static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(a_desc) & 0xF) * 4;
	}

	bool Succeeded(HRESULT a_result, std::string_view a_step)
	{
		if (FAILED(a_result)) {
			SKSE::log::error("item picture: {} failed with {:08X}", a_step, static_cast<std::uint32_t>(a_result));
		}
		return SUCCEEDED(a_result);
	}

	ComPtr<ID3DBlob> Compile(const char* a_entry, const char* a_target)
	{
		ComPtr<ID3DBlob> code;
		ComPtr<ID3DBlob> errors;
		const auto       result = D3DCompile(kShader.data(), kShader.size(), nullptr, nullptr, nullptr, a_entry, a_target, 0, 0, &code, &errors);
		if (!Succeeded(result, a_entry) && errors) {
			SKSE::log::error("{}", static_cast<const char*>(errors->GetBufferPointer()));
		}
		return code;
	}

	std::optional<Pipeline> CreatePipeline(ID3D11Device* a_device)
	{
		Pipeline   made;
		const auto pixelCode = Compile("PS", "ps_5_0");
		made.vertexCode = Compile("VS", "vs_5_0");
		if (!made.vertexCode || !pixelCode) {
			return std::nullopt;
		}

		D3D11_SAMPLER_DESC sampler{};
		sampler.Filter = D3D11_FILTER_ANISOTROPIC;
		sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
		sampler.MaxAnisotropy = 8;
		sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
		sampler.MaxLOD = D3D11_FLOAT32_MAX;

		D3D11_RASTERIZER_DESC rasterizer{};
		rasterizer.FillMode = D3D11_FILL_SOLID;
		rasterizer.CullMode = D3D11_CULL_NONE;
		rasterizer.DepthClipEnable = TRUE;

		CD3D11_TEXTURE2D_DESC   color(DXGI_FORMAT_R8G8B8A8_UNORM, kDrawSize, kDrawSize, 1, 1, D3D11_BIND_RENDER_TARGET);
		CD3D11_TEXTURE2D_DESC   depth(DXGI_FORMAT_D32_FLOAT, kDrawSize, kDrawSize, 1, 1, D3D11_BIND_DEPTH_STENCIL);
		CD3D11_TEXTURE2D_DESC   readback(DXGI_FORMAT_R8G8B8A8_UNORM, kDrawSize, kDrawSize, 1, 1, 0, D3D11_USAGE_STAGING, D3D11_CPU_ACCESS_READ);
		ComPtr<ID3D11Texture2D> depthTexture;

		const bool done =
			Succeeded(a_device->CreateVertexShader(made.vertexCode->GetBufferPointer(), made.vertexCode->GetBufferSize(), nullptr, &made.vertexShader), "vertex shader") &&
			Succeeded(a_device->CreatePixelShader(pixelCode->GetBufferPointer(), pixelCode->GetBufferSize(), nullptr, &made.pixelShader), "pixel shader") &&
			Succeeded(a_device->CreateSamplerState(&sampler, &made.sampler), "sampler") &&
			Succeeded(a_device->CreateRasterizerState(&rasterizer, &made.rasterizer), "rasterizer") &&
			Succeeded(a_device->CreateTexture2D(&color, nullptr, &made.color), "color texture") &&
			Succeeded(a_device->CreateRenderTargetView(made.color.Get(), nullptr, &made.colorView), "color view") &&
			Succeeded(a_device->CreateTexture2D(&depth, nullptr, &depthTexture), "depth texture") &&
			Succeeded(a_device->CreateDepthStencilView(depthTexture.Get(), nullptr, &made.depthView), "depth view") &&
			Succeeded(a_device->CreateTexture2D(&readback, nullptr, &made.readback), "readback texture");
		return done ? std::optional(std::move(made)) : std::nullopt;
	}

	// The model is only a template in the game's cache, so its world transforms are worked out here.
	void CollectMeshes(RE::NiAVObject* a_object, const RE::NiTransform& a_parent, std::vector<Mesh>& a_meshes)
	{
		using Vertex = RE::BSGraphics::Vertex;

		if (!a_object || a_object->GetAppCulled()) {
			return;
		}
		const auto world = a_parent * a_object->local;

		if (auto* node = a_object->AsNode()) {
			for (const auto& child : node->GetChildren()) {
				CollectMeshes(child.get(), world, a_meshes);
			}
			return;
		}

		auto* shape = a_object->AsTriShape();
		if (!shape) {
			return;
		}
		auto&      geometry = shape->GetGeometryRuntimeData();
		const auto skip = [&](std::string_view a_reason) { SKSE::log::info("item picture: skipped \"{}\", {}", a_object->name.c_str(), a_reason); };

		auto* buffers = geometry.rendererData;
		if (!buffers || !buffers->vertexBuffer || !buffers->indexBuffer) {
			return skip("no buffers"sv);
		}
		if (!buffers->vertexDesc.HasFlag(Vertex::VF_UV) || !buffers->vertexDesc.HasFlag(Vertex::VF_NORMAL)) {
			return skip("no texture coordinates or normals"sv);
		}
		auto* lighting = shape->lightingShaderProp_cast();
		auto* material = lighting ? static_cast<RE::BSLightingShaderMaterialBase*>(lighting->GetBaseMaterial()) : nullptr;
		if (!material) {
			return skip("no lighting material"sv);
		}
		auto* texture = material->diffuseTexture ? material->diffuseTexture->rendererTexture : nullptr;
		if (!texture || !texture->resourceView) {
			return skip("texture is not loaded"sv);
		}

		const auto* alpha = geometry.alphaProperty.get();
		float       threshold = 0.0f;
		if (alpha && alpha->GetAlphaTesting()) {
			threshold = alpha->alphaThreshold / 255.0f;
		} else if (alpha && alpha->GetAlphaBlending()) {
			threshold = 0.5f;
		}

		const auto& counts = shape->GetTrishapeRuntimeData();
		a_meshes.push_back({ world, buffers, REX::W32::AsReal(texture->resourceView), counts.triangleCount, counts.vertexCount, threshold });
	}

	template <class F>
	void ForEachPoint(const std::vector<Mesh>& a_meshes, F a_visit)
	{
		for (const auto& mesh : a_meshes) {
			const auto* data = mesh.buffers->rawVertexData;
			const auto  stride = Stride(mesh.buffers->vertexDesc);
			for (std::uint32_t i = 0; data && i < mesh.vertices; ++i) {
				RE::NiPoint3 point;
				std::memcpy(&point, data + i * stride, sizeof(point));
				a_visit(mesh.world * point);
			}
		}
	}

	struct Bounds
	{
		RE::NiPoint3 low{ FLT_MAX, FLT_MAX, FLT_MAX };
		RE::NiPoint3 high{ -FLT_MAX, -FLT_MAX, -FLT_MAX };

		void Add(const RE::NiPoint3& a_point)
		{
			low = { std::min(low.x, a_point.x), std::min(low.y, a_point.y), std::min(low.z, a_point.z) };
			high = { std::max(high.x, a_point.x), std::max(high.y, a_point.y), std::max(high.z, a_point.z) };
		}
	};

	// Looks at the widest side of the model, turned a little so that it has depth.
	std::optional<View> ChooseView(const std::vector<Mesh>& a_meshes)
	{
		Bounds model;
		ForEachPoint(a_meshes, [&](const RE::NiPoint3& a_point) { model.Add(a_point); });
		if (model.low.x > model.high.x) {
			return std::nullopt;
		}

		const auto size = model.high - model.low;
		View       view;
		if (size.z < size.x && size.z < size.y) {
			view.forward = { 0, 0, -1 };
			view.up = size.x > size.y ? RE::NiPoint3{ 1, 0, 0 } : RE::NiPoint3{ 0, 1, 0 };
		} else {
			view.forward = size.x < size.y ? RE::NiPoint3{ 1, 0, 0 } : RE::NiPoint3{ 0, 1, 0 };
			view.up = { 0, 0, 1 };
		}
		view.right = view.forward.Cross(view.up);
		view.forward += view.right * 0.35f - view.up * 0.3f;
		view.forward.Unitize();
		view.right = view.forward.Cross(view.up);
		view.right.Unitize();
		view.up = view.right.Cross(view.forward);

		Bounds seen;
		ForEachPoint(a_meshes, [&](const RE::NiPoint3& a_point) { seen.Add({ a_point.Dot(view.right), a_point.Dot(view.up), a_point.Dot(view.forward) }); });
		const auto extent = seen.high - seen.low;
		view.center = (seen.high + seen.low) * 0.5f;
		view.scale = 2.0f * kFill / std::max({ extent.x, extent.y, 0.001f });
		view.depth = std::max(extent.z, 0.001f);
		return view;
	}

	MeshConstants Constants(const Mesh& a_mesh, const View& a_view)
	{
		// The row that gives the coordinate of a model point along a_axis.
		const auto row = [&](const RE::NiPoint3& a_axis, float a_scale, float a_offset) {
			const auto& rotate = a_mesh.world.rotate.entry;
			const auto  along = [&](int a_column) {
                return (rotate[0][a_column] * a_axis.x + rotate[1][a_column] * a_axis.y + rotate[2][a_column] * a_axis.z) * a_mesh.world.scale * a_scale;
			};
			return DirectX::XMFLOAT4(along(0), along(1), along(2), a_mesh.world.translate.Dot(a_axis) * a_scale + a_offset);
		};

		const float depthScale = 0.98f / a_view.depth;
		return {
			.toClip = {
				row(a_view.right, a_view.scale, -a_view.center.x * a_view.scale),
				row(a_view.up, a_view.scale, -a_view.center.y * a_view.scale),
				row(a_view.forward, depthScale, 0.5f - a_view.center.z * depthScale) },
			.toView = { row(a_view.right, 1, 0), row(a_view.up, 1, 0), row(a_view.forward, -1, 0) },
			.alphaThreshold = a_mesh.alphaThreshold
		};
	}

	void DrawMesh(ID3D11Device* a_device, ID3D11DeviceContext* a_context, const Pipeline& a_pipeline, const Mesh& a_mesh, const View& a_view)
	{
		using Vertex = RE::BSGraphics::Vertex;

		const auto                     desc = a_mesh.buffers->vertexDesc;
		const D3D11_INPUT_ELEMENT_DESC elements[]{
			{ "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "TEXCOORD", 0, DXGI_FORMAT_R16G16_FLOAT, 0, desc.GetAttributeOffset(Vertex::VA_TEXCOORD0), D3D11_INPUT_PER_VERTEX_DATA, 0 },
			{ "NORMAL", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, desc.GetAttributeOffset(Vertex::VA_NORMAL), D3D11_INPUT_PER_VERTEX_DATA, 0 },
		};
		const auto                   constants = Constants(a_mesh, a_view);
		const CD3D11_BUFFER_DESC     bufferDesc(sizeof(constants), D3D11_BIND_CONSTANT_BUFFER, D3D11_USAGE_IMMUTABLE);
		const D3D11_SUBRESOURCE_DATA bufferData{ &constants, 0, 0 };
		ComPtr<ID3D11InputLayout>    layout;
		ComPtr<ID3D11Buffer>         buffer;
		if (!Succeeded(a_device->CreateInputLayout(elements, static_cast<UINT>(std::size(elements)), a_pipeline.vertexCode->GetBufferPointer(), a_pipeline.vertexCode->GetBufferSize(), &layout), "input layout") ||
			!Succeeded(a_device->CreateBuffer(&bufferDesc, &bufferData, &buffer), "constant buffer")) {
			return;
		}

		auto* const vertices = REX::W32::AsReal(a_mesh.buffers->vertexBuffer);
		const UINT  stride = Stride(desc);
		const UINT  offset = 0;
		a_context->IASetInputLayout(layout.Get());
		a_context->IASetVertexBuffers(0, 1, &vertices, &stride, &offset);
		a_context->IASetIndexBuffer(REX::W32::AsReal(a_mesh.buffers->indexBuffer), DXGI_FORMAT_R16_UINT, 0);
		a_context->VSSetConstantBuffers(0, 1, buffer.GetAddressOf());
		a_context->PSSetConstantBuffers(0, 1, buffer.GetAddressOf());
		a_context->PSSetShaderResources(0, 1, &a_mesh.texture);
		a_context->DrawIndexed(a_mesh.triangles * 3, 0, 0);
	}

	ComPtr<ID3D11CommandList> Record(ID3D11Device* a_device, const Pipeline& a_pipeline, const std::vector<Mesh>& a_meshes, const View& a_view)
	{
		ComPtr<ID3D11DeviceContext> context;
		if (!Succeeded(a_device->CreateDeferredContext(0, &context), "deferred context")) {
			return nullptr;
		}

		const float                  clear[4]{};
		const CD3D11_VIEWPORT        viewport(0.0f, 0.0f, static_cast<float>(kDrawSize), static_cast<float>(kDrawSize));
		ID3D11RenderTargetView* const target = a_pipeline.colorView.Get();
		context->ClearRenderTargetView(target, clear);
		context->ClearDepthStencilView(a_pipeline.depthView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
		context->OMSetRenderTargets(1, &target, a_pipeline.depthView.Get());
		context->RSSetViewports(1, &viewport);
		context->RSSetState(a_pipeline.rasterizer.Get());
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->VSSetShader(a_pipeline.vertexShader.Get(), nullptr, 0);
		context->PSSetShader(a_pipeline.pixelShader.Get(), nullptr, 0);
		context->PSSetSamplers(0, 1, a_pipeline.sampler.GetAddressOf());
		for (const auto& mesh : a_meshes) {
			DrawMesh(a_device, context.Get(), a_pipeline, mesh, a_view);
		}

		ComPtr<ID3D11CommandList> commands;
		Succeeded(context->FinishCommandList(FALSE, &commands), "command list");
		return commands;
	}

	// Averages the large drawing down to the picture, weighing colors by their opacity.
	std::vector<std::uint8_t> Shrink(const D3D11_MAPPED_SUBRESOURCE& a_drawing)
	{
		std::vector<std::uint8_t> pixels(kSize * kSize * 4);
		for (std::uint32_t y = 0; y < kSize; ++y) {
			for (std::uint32_t x = 0; x < kSize; ++x) {
				std::uint32_t color[3]{};
				std::uint32_t opacity = 0;
				for (std::uint32_t sample = 0; sample < kSamples * kSamples; ++sample) {
					const auto* from = static_cast<const std::uint8_t*>(a_drawing.pData) +
					                   (y * kSamples + sample / kSamples) * a_drawing.RowPitch + (x * kSamples + sample % kSamples) * 4;
					for (int i = 0; i < 3; ++i) {
						color[i] += from[i] * from[3];
					}
					opacity += from[3];
				}
				auto* to = &pixels[(y * kSize + x) * 4];
				for (int i = 0; i < 3; ++i) {
					to[i] = static_cast<std::uint8_t>(opacity ? color[i] / opacity : 0);
				}
				to[3] = static_cast<std::uint8_t>(opacity / (kSamples * kSamples));
			}
		}
		return pixels;
	}

	std::vector<std::uint8_t> Execute(ID3D11DeviceContext* a_context, const Pipeline& a_pipeline, ID3D11CommandList* a_commands)
	{
		auto* const renderer = RE::BSGraphics::Renderer::GetSingleton();
		renderer->Lock();  // the render thread uses the same context
		a_context->ExecuteCommandList(a_commands, TRUE);
		// Copied here and not in the command list: Map waits only for copies made on this context.
		a_context->CopyResource(a_pipeline.readback.Get(), a_pipeline.color.Get());

		std::vector<std::uint8_t> pixels;
		D3D11_MAPPED_SUBRESOURCE  drawing;
		if (Succeeded(a_context->Map(a_pipeline.readback.Get(), 0, D3D11_MAP_READ, 0, &drawing), "reading back")) {
			pixels = Shrink(drawing);
			a_context->Unmap(a_pipeline.readback.Get(), 0);
		}
		renderer->Unlock();
		return pixels;
	}
}

std::string ItemPicture::Draw(const RE::TESModel& a_model)
{
	auto&       data = RE::BSGraphics::Renderer::GetSingleton()->GetRuntimeData();
	auto* const device = REX::W32::AsReal(data.forwarder);
	auto* const context = REX::W32::AsReal(data.context);

	static const auto pipeline = CreatePipeline(device);
	if (!pipeline) {
		return {};
	}

	RE::NiPointer<RE::NiNode>             root;
	const RE::BSModelDB::DBTraits::ArgsType args{};
	if (const auto error = RE::BSModelDB::Demand(a_model.GetModel(), root, args); error != RE::BSResource::ErrorCode::kNone || !root) {
		SKSE::log::error("item picture: could not load {}", a_model.GetModel());
		return {};
	}

	std::vector<Mesh> meshes;
	CollectMeshes(root.get(), {}, meshes);
	const auto view = ChooseView(meshes);
	if (!view) {
		SKSE::log::error("item picture: nothing to draw in {}", a_model.GetModel());
		return {};
	}

	const auto commands = Record(device, *pipeline, meshes, *view);
	if (!commands) {
		return {};
	}
	const auto pixels = Execute(context, *pipeline, commands.Get());
	if (pixels.empty()) {
		return {};
	}
	const std::string_view bytes(reinterpret_cast<const char*>(pixels.data()), pixels.size());
	SKSE::log::info("item picture: {} drawn, content {:016X}", a_model.GetModel(), std::hash<std::string_view>{}(bytes));
	return Png::ToDataUrl(pixels, kSize, kSize);
}
