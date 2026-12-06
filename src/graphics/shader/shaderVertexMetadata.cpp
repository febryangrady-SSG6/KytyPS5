#include "graphics/shader/shaderVertexMetadata.h"

#include <array>
#include <cstring>

namespace Libs::Graphics {

bool ShaderReadVertexMetadata(const ShaderMappedData& data, uint32_t max_user_sgprs,
                              ShaderVertexMetadata& metadata, std::string* error) {
	if (data.user_data == nullptr) {
		return ShaderError::Fail(error, "missing user-data header");
	}

	ShaderUserData user_data {};
	std::memcpy(&user_data, data.user_data, sizeof(user_data));

	constexpr uint32_t DirectResourceCount = static_cast<uint32_t>(DirectResourceType::Last) + 1u;
	if (user_data.direct_resource_count > DirectResourceCount) {
		return ShaderError::Fail(error,
		                         "direct-resource count exceeds the known resource domain");
	}

	std::array<uint16_t, DirectResourceCount> direct_offsets;
	const auto                                direct_size =
	    static_cast<uint64_t>(user_data.direct_resource_count) * sizeof(uint16_t);
	if (direct_size != 0) {
		if (user_data.direct_resource_offset == nullptr) {
			return ShaderError::Fail(error, "missing direct-resource offsets");
		}
		std::memcpy(direct_offsets.data(), user_data.direct_resource_offset, direct_size);
	}

	int32_t vertex_buffer_reg = -1;
	int32_t vertex_attrib_reg = -1;
	for (uint32_t type = 0; type < user_data.direct_resource_count; type++) {
		const auto reg = direct_offsets[type];
		if (reg == ILLEGAL_DIRECT_OFFSET) {
			continue;
		}
		switch (static_cast<DirectResourceType>(type)) {
			case DirectResourceType::PtrVertexBufferTable: vertex_buffer_reg = reg; break;
			case DirectResourceType::PtrVertexAttribDescTable: vertex_attrib_reg = reg; break;
			default: break;
		}
	}

	if (vertex_attrib_reg >= 0 && vertex_buffer_reg < 0) {
		return ShaderError::Fail(error, "vertex attribute table requires a vertex buffer table");
	}
	if (vertex_buffer_reg < 0) {
		metadata.vertex_buffer_reg     = -1;
		metadata.vertex_attrib_reg     = -1;
		metadata.input_semantics_count = 0;
		return true;
	}
	if (static_cast<uint32_t>(vertex_buffer_reg) + 1u >= max_user_sgprs) {
		return ShaderError::Fail(error, "vertex table pointer exceeds the user-SGPR domain");
	}
	if (vertex_attrib_reg < 0) {
		metadata.vertex_buffer_reg     = vertex_buffer_reg;
		metadata.vertex_attrib_reg     = -1;
		metadata.input_semantics_count = 0;
		return true;
	}
	if (static_cast<uint32_t>(vertex_attrib_reg) + 1u >= max_user_sgprs) {
		return ShaderError::Fail(error, "vertex table pointer exceeds the user-SGPR domain");
	}
	if (data.num_input_semantics == 0 ||
	    data.num_input_semantics > ShaderVertexInputInfo::RES_MAX) {
		return ShaderError::Fail(error, "vertex semantic count is outside the supported domain");
	}

	const auto semantic_size =
	    static_cast<uint64_t>(data.num_input_semantics) * sizeof(ShaderSemantic);
	if (data.input_semantics == nullptr) {
		return ShaderError::Fail(error, "missing vertex input semantics");
	}
	metadata.vertex_buffer_reg     = vertex_buffer_reg;
	metadata.vertex_attrib_reg     = vertex_attrib_reg;
	metadata.input_semantics_count = data.num_input_semantics;
	std::memcpy(metadata.input_semantics.data(), data.input_semantics, semantic_size);
	return true;
}

} // namespace Libs::Graphics
