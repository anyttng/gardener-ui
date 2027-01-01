#include "ItemPicture.h"

#include "Canvas.h"
#include "GameFile.h"
#include "Png.h"

#include <DirectXPackedVector.h>

namespace
{
	constexpr std::uint32_t kSize = 256;
	constexpr float         kFill = 0.94f;  // part of the picture the model takes

	struct Mesh
	{
		RE::NiTransform                  world;
		const RE::BSGraphics::TriShape*  shape;  // only its copies in memory are used, never its buffers on the graphics card
		std::string                      texturePath;
		std::uint32_t                    triangles;
		std::uint32_t                    vertices;
		float                            alphaThreshold;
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

	std::uint32_t Stride(RE::BSGraphics::VertexDesc a_desc)
	{
		return static_cast<std::uint32_t>(std::bit_cast<std::uint64_t>(a_desc) & 0xF) * 4;
	}

	// Models name their textures from the Data folder, from its textures folder, or from the folder of whoever made them.
	std::string TexturePathOf(RE::BSLightingShaderMaterialBase& a_material)
	{
		constexpr auto kFolder = "textures\\"sv;

		const char* path = a_material.textureSet ? a_material.textureSet->GetTexturePath(RE::BSTextureSet::Texture::kDiffuse) : nullptr;
		if ((!path || !*path) && a_material.diffuseTexture) {
			path = a_material.diffuseTexture->name.c_str();
		}
		if (!path || !*path) {
			return {};
		}

		std::string out(path);
		std::ranges::replace(out, '/', '\\');
		std::ranges::transform(out, out.begin(), [](unsigned char a_char) { return static_cast<char>(std::tolower(a_char)); });
		const auto folder = out.find(kFolder);
		return folder == std::string::npos ? std::string(kFolder) + out : out.substr(folder);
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

		const auto* const data = geometry.rendererData;
		if (!data || !data->rawVertexData || !data->rawIndexData) {
			return skip("no mesh in memory"sv);
		}
		if (!data->vertexDesc.HasFlag(Vertex::VF_UV) || !data->vertexDesc.HasFlag(Vertex::VF_NORMAL)) {
			return skip("no texture coordinates or normals"sv);
		}
		auto* lighting = shape->lightingShaderProp_cast();
		auto* material = lighting ? static_cast<RE::BSLightingShaderMaterialBase*>(lighting->GetBaseMaterial()) : nullptr;
		if (!material) {
			return skip("no lighting material"sv);
		}
		auto texturePath = TexturePathOf(*material);
		if (texturePath.empty()) {
			return skip("no texture"sv);
		}

		const auto* alpha = geometry.alphaProperty.get();
		float       threshold = 0.0f;
		if (alpha && alpha->GetAlphaTesting()) {
			threshold = alpha->alphaThreshold / 255.0f;
		} else if (alpha && alpha->GetAlphaBlending()) {
			threshold = 0.5f;
		}

		const auto& counts = shape->GetTrishapeRuntimeData();
		a_meshes.push_back({ world, data, std::move(texturePath), counts.triangleCount, counts.vertexCount, threshold });
	}

	template <class F>
	void ForEachPoint(const std::vector<Mesh>& a_meshes, F a_visit)
	{
		for (const auto& mesh : a_meshes) {
			const auto* data = mesh.shape->rawVertexData;
			const auto  stride = Stride(mesh.shape->vertexDesc);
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

	std::vector<Canvas::Point> PointsOf(const Mesh& a_mesh, const View& a_view)
	{
		using Vertex = RE::BSGraphics::Vertex;

		const auto  desc = a_mesh.shape->vertexDesc;
		const auto  stride = Stride(desc);
		const auto  placeOffset = desc.GetAttributeOffset(Vertex::VA_TEXCOORD0);
		const auto  normalOffset = desc.GetAttributeOffset(Vertex::VA_NORMAL);
		const float depthScale = 0.98f / a_view.depth;

		std::vector<Canvas::Point> points;
		points.reserve(a_mesh.vertices);
		for (std::uint32_t i = 0; i < a_mesh.vertices; ++i) {
			const auto*                                        data = a_mesh.shape->rawVertexData + i * stride;
			RE::NiPoint3                                       position;
			std::array<DirectX::PackedVector::HALF, 2>         place;
			std::array<std::uint8_t, 3>                        packed;
			std::memcpy(&position, data, sizeof(position));
			std::memcpy(&place, data + placeOffset, sizeof(place));
			std::memcpy(&packed, data + normalOffset, sizeof(packed));

			const auto at = a_mesh.world * position;
			const auto normal = a_mesh.world.rotate * RE::NiPoint3(packed[0] / 127.5f - 1, packed[1] / 127.5f - 1, packed[2] / 127.5f - 1);
			points.push_back({
				.x = (at.Dot(a_view.right) - a_view.center.x) * a_view.scale,
				.y = (at.Dot(a_view.up) - a_view.center.y) * a_view.scale,
				.depth = (at.Dot(a_view.forward) - a_view.center.z) * depthScale,
				.u = DirectX::PackedVector::XMConvertHalfToFloat(place[0]),
				.v = DirectX::PackedVector::XMConvertHalfToFloat(place[1]),
				.normal = { normal.Dot(a_view.right), normal.Dot(a_view.up), -normal.Dot(a_view.forward) } });
		}
		return points;
	}

	// All that drawing needs, so that it can go on without the game.
	struct Part
	{
		std::vector<Canvas::Point> points;
		std::vector<std::uint16_t> indices;
		DdsTexture                 texture;
		float                      alphaThreshold;
	};

	std::vector<Part> PartsOf(const std::vector<Mesh>& a_meshes, const View& a_view)
	{
		std::vector<Part> parts;
		for (const auto& mesh : a_meshes) {
			std::string reason;
			auto        texture = DdsTexture::Read(GameFile::Read(mesh.texturePath), reason);
			if (!texture) {
				SKSE::log::error("item picture: texture {}: {}", mesh.texturePath, reason);
				continue;
			}
			const auto* const indices = mesh.shape->rawIndexData;
			parts.push_back({ PointsOf(mesh, a_view), { indices, indices + mesh.triangles * std::size_t{ 3 } }, std::move(*texture), mesh.alphaThreshold });
		}
		return parts;
	}

	std::vector<Part> Load(const RE::TESModel& a_model)
	{
		RE::NiPointer<RE::NiNode>               root;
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

		auto parts = PartsOf(meshes, *view);
		if (parts.empty()) {
			SKSE::log::error("item picture: no part of {} could be drawn", a_model.GetModel());
		}
		return parts;
	}
}

void ItemPicture::Draw(const RE::TESModel& a_model, std::function<void(const std::string&)> a_onDone)
{
	SKSE::log::info("item picture: drawing {}", a_model.GetModel());

	auto parts = Load(a_model);
	if (parts.empty()) {
		a_onDone({});
		return;
	}

	std::thread([parts = std::move(parts), onDone = std::move(a_onDone)]() mutable {
		Canvas canvas(kSize);
		for (auto& part : parts) {
			canvas.Draw(part.points, part.indices, part.texture, part.alphaThreshold);
		}
		SKSE::GetTaskInterface()->AddTask([picture = Png::ToDataUrl(canvas.Finish(), kSize, kSize), onDone = std::move(onDone)] {
			SKSE::log::info("item picture: done");
			onDone(picture);
		});
	}).detach();
}
