-- Shared GLSL for the HoneySelect character shaders.
--
-- Ported from Assets/Shader/Skin.shader in the HoneySelect project. That shader
-- is built on Unity URP (GetMainLight, shadow cascades, additional-light loops),
-- none of which exist here, so the technique is reproduced rather than the code:
-- a LUT-indexed wrap-around diffuse for the subsurface look, plus a Blinn-Phong
-- specular masked by a smoothness map.

local vs = [[
#ifndef SKIN_ON
	#define SKIN_ON 0
#endif

VK_UNIFORM_BINDING(0) uniform PerView
{
	mat4 u_view_matrix;
	mat4 u_projection_matrix;
	vec4 u_camera_pos;
};
VK_UNIFORM_BINDING(1) uniform PerRenderer
{
	mat4 u_model_matrix;
};
VK_UNIFORM_BINDING(3) uniform PerMaterialVertex
{
	vec4 u_texture_scale_offset;
};
layout(location = 0) in vec4 i_vertex;
layout(location = 2) in vec2 i_uv;
layout(location = 4) in vec3 i_normal;
layout(location = 5) in vec4 i_tangent;
VK_LAYOUT_LOCATION(0) out vec3 v_pos;
VK_LAYOUT_LOCATION(1) out vec2 v_uv;
VK_LAYOUT_LOCATION(2) out vec3 v_normal;
VK_LAYOUT_LOCATION(3) out vec3 v_camera_pos;
VK_LAYOUT_LOCATION(4) out vec4 v_tangent;

#if (SKIN_ON == 1)
	VK_UNIFORM_BINDING(2) uniform PerRendererBones
	{
		vec4 u_bones[210];
	};
	layout(location = 6) in vec4 i_bone_weights;
	layout(location = 7) in vec4 i_bone_indices;
	mat4 skin_mat()
	{
		int index_0 = int(i_bone_indices.x);
		int index_1 = int(i_bone_indices.y);
		int index_2 = int(i_bone_indices.z);
		int index_3 = int(i_bone_indices.w);
		float weights_0 = i_bone_weights.x;
		float weights_1 = i_bone_weights.y;
		float weights_2 = i_bone_weights.z;
		float weights_3 = i_bone_weights.w;
		mat4 bone_0 = mat4(u_bones[index_0*3], u_bones[index_0*3+1], u_bones[index_0*3+2], vec4(0, 0, 0, 1));
		mat4 bone_1 = mat4(u_bones[index_1*3], u_bones[index_1*3+1], u_bones[index_1*3+2], vec4(0, 0, 0, 1));
		mat4 bone_2 = mat4(u_bones[index_2*3], u_bones[index_2*3+1], u_bones[index_2*3+2], vec4(0, 0, 0, 1));
		mat4 bone_3 = mat4(u_bones[index_3*3], u_bones[index_3*3+1], u_bones[index_3*3+2], vec4(0, 0, 0, 1));
		return bone_0 * weights_0 + bone_1 * weights_1 + bone_2 * weights_2 + bone_3 * weights_3;
	}
#endif

void main()
{
#if (SKIN_ON == 1)
	mat4 model_matrix = skin_mat();
#else
	mat4 model_matrix = u_model_matrix;
#endif

	vec4 world_pos = vec4(i_vertex.xyz, 1.0) * model_matrix;
	gl_Position = world_pos * u_view_matrix * u_projection_matrix;
	v_pos = world_pos.xyz;
	v_uv = i_uv * u_texture_scale_offset.xy + u_texture_scale_offset.zw;
	v_normal = (vec4(i_normal, 0.0) * model_matrix).xyz;
	v_tangent = vec4((vec4(i_tangent.xyz, 0.0) * model_matrix).xyz, i_tangent.w);
	v_camera_pos = u_camera_pos.xyz;

	vk_convert();
}
]]

-- Skin: wrap-around diffuse read through a LUT, so light bleeds past the
-- terminator the way subsurface scattering does, plus a tight specular.
local skin_fs = [[
#ifndef LIGHT_ADD_ON
	#define LIGHT_ADD_ON 0
#endif

precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_texture;
VK_SAMPLER_BINDING(1) uniform sampler2D u_lut_texture;
VK_SAMPLER_BINDING(2) uniform sampler2D u_normal_map;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_color;
	vec4 u_skin_params;
};
VK_UNIFORM_BINDING(6) uniform PerLightFragment
{
	vec4 u_ambient_color;
	vec4 u_light_pos;
	vec4 u_light_color;
	vec4 u_light_atten;
	vec4 u_spot_light_dir;
	vec4 u_shadow_params;
};
VK_LAYOUT_LOCATION(0) in vec3 v_pos;
VK_LAYOUT_LOCATION(1) in vec2 v_uv;
VK_LAYOUT_LOCATION(2) in vec3 v_normal;
VK_LAYOUT_LOCATION(3) in vec3 v_camera_pos;
VK_LAYOUT_LOCATION(4) in vec4 v_tangent;
layout(location = 0) out vec4 o_color;

void main()
{
	// tangent-space normal map -> world normal
	vec3 geo_n = normalize(v_normal);
	vec3 geo_t = normalize(v_tangent.xyz);
	geo_t = normalize(geo_t - geo_n * dot(geo_n, geo_t));   // orthogonalize
	vec3 geo_b = cross(geo_n, geo_t) * v_tangent.w;
	vec3 n_ts = texture(u_normal_map, v_uv).xyz * 2.0 - 1.0;
	vec3 normal = normalize(geo_t * n_ts.x + geo_b * n_ts.y + geo_n * n_ts.z);

	vec3 light_dir = normalize(u_light_pos.xyz - v_pos * u_light_pos.w);
	vec3 view_dir = normalize(v_camera_pos - v_pos);

	vec4 albedo = texture(u_texture, v_uv) * u_color;

	// x = scatter radius, y = shininess, z = specular strength.
	float scatter = u_skin_params.x;
	float shininess = max(u_skin_params.y, 1.0);
	float spec_scale = u_skin_params.z;

	// Half-lambert so the LUT can be indexed across the whole sphere.
	float nl = clamp(dot(normal, light_dir) * 0.5 + 0.5, 0.0, 1.0);
	vec3 lut = texture(u_lut_texture, vec2(nl, clamp(scatter, 0.02, 0.98))).rgb;
	vec3 diffuse = albedo.rgb * u_light_color.rgb * lut;

	vec3 half_dir = normalize(light_dir + view_dir);
	float nh = clamp(dot(normal, half_dir), 0.0, 1.0);
	vec3 specular = u_light_color.rgb * pow(nh, shininess) * spec_scale;

	// hemispherical ambient (environment fill): warm dark below, sky color above
	vec3 sky = u_ambient_color.rgb;
	vec3 ground = u_ambient_color.rgb * vec3(0.5, 0.45, 0.45);
	vec3 ambient = mix(ground, sky, normal.y * 0.5 + 0.5);

	vec3 color = diffuse + specular + albedo.rgb * ambient;

#if (LIGHT_ADD_ON == 1)
	o_color = vec4(0.0);
#else
	o_color = vec4(color, albedo.a);
#endif
}
]]

-- Eyes and hair: plain textured lighting, but alpha-blended and drawn after
-- opaque geometry.
local transparent_fs = [[
#ifndef LIGHT_ADD_ON
	#define LIGHT_ADD_ON 0
#endif

precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_texture;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_color;
	vec4 u_skin_params;
};
VK_UNIFORM_BINDING(6) uniform PerLightFragment
{
	vec4 u_ambient_color;
	vec4 u_light_pos;
	vec4 u_light_color;
	vec4 u_light_atten;
	vec4 u_spot_light_dir;
	vec4 u_shadow_params;
};
VK_LAYOUT_LOCATION(0) in vec3 v_pos;
VK_LAYOUT_LOCATION(1) in vec2 v_uv;
VK_LAYOUT_LOCATION(2) in vec3 v_normal;
VK_LAYOUT_LOCATION(3) in vec3 v_camera_pos;
layout(location = 0) out vec4 o_color;

void main()
{
	vec3 normal = normalize(v_normal);
	vec3 light_dir = normalize(u_light_pos.xyz - v_pos * u_light_pos.w);

	vec4 albedo = texture(u_texture, v_uv) * u_color;

	// hemispherical ambient (matches the skin pass) so decals/hair share the
	// character's exposure and don't blow out when the key light stacks on top
	vec3 sky = u_ambient_color.rgb;
	vec3 ground = u_ambient_color.rgb * vec3(0.5, 0.45, 0.45);
	vec3 ambient = mix(ground, sky, normal.y * 0.5 + 0.5);

	float nl = clamp(dot(normal, light_dir), 0.0, 1.0);
	vec3 color = albedo.rgb * (u_light_color.rgb * nl + ambient);

#if (LIGHT_ADD_ON == 1)
	o_color = vec4(0.0);
#else
	o_color = vec4(color, albedo.a);
#endif
}
]]

-- Uniform blocks are shared by every pass. Member order must match the GLSL
-- declaration order because offsets are a running sum of the sizes.
local uniforms = {
	{
		name = "PerView",
		binding = 0,
		members = {
			{ name = "u_view_matrix", size = 64 },
			{ name = "u_projection_matrix", size = 64 },
			{ name = "u_camera_pos", size = 16 },
		},
	},
	{
		name = "PerRenderer",
		binding = 1,
		members = {
			{ name = "u_model_matrix", size = 64 },
		},
	},
	{
		name = "PerRendererBones",
		binding = 2,
		members = {
			{ name = "u_bones", size = 16 * 210 },
		},
	},
	{
		name = "PerMaterialVertex",
		binding = 3,
		members = {
			{ name = "u_texture_scale_offset", size = 16 },
		},
	},
	{
		name = "PerMaterialFragment",
		binding = 4,
		members = {
			{ name = "u_color", size = 16 },
			{ name = "u_skin_params", size = 16 },
		},
	},
	{
		name = "PerLightFragment",
		binding = 6,
		members = {
			{ name = "u_ambient_color", size = 16 },
			{ name = "u_light_pos", size = 16 },
			{ name = "u_light_color", size = 16 },
			{ name = "u_light_atten", size = 16 },
			{ name = "u_spot_light_dir", size = 16 },
			{ name = "u_shadow_params", size = 16 },
		},
	},
}

local skin_samplers = {
	{
		name = "PerMaterialFragment",
		binding = 4,
		samplers = {
			{ name = "u_texture", binding = 0 },
			{ name = "u_lut_texture", binding = 1 },
			{ name = "u_normal_map", binding = 2 },
		},
	},
}

local texture_samplers = {
	{
		name = "PerMaterialFragment",
		binding = 4,
		samplers = {
			{ name = "u_texture", binding = 0 },
		},
	},
}

return {
	vs = vs,
	skin_fs = skin_fs,
	transparent_fs = transparent_fs,
	uniforms = uniforms,
	skin_samplers = skin_samplers,
	texture_samplers = texture_samplers,
}
