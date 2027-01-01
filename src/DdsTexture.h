#pragma once

#include <d3d11.h>
#include <wrl/client.h>

namespace DdsTexture
{
	// Puts a flat DDS picture with its smaller copies onto a graphics device.
	// Returns null and a reason when the file is damaged or of a kind that Skyrim's own textures are not.
	Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> Create(ID3D11Device* a_device, std::string_view a_file, std::string& a_reason);
}
