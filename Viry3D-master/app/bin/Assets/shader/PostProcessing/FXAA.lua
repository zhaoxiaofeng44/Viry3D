-- FXAA 3.11 quality preset post shader (luma-based edge AA)

local vs = [[
layout(location = 0) in vec4 i_vertex;
layout(location = 2) in vec2 i_uv;
VK_LAYOUT_LOCATION(0) out vec2 v_uv;
void main()
{
	gl_Position = vec4(i_vertex.xyz, 1.0);
	v_uv = i_uv;

	vk_convert();
}
]]

local fs = [[
precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_texture;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_texel_size;  // xy=1/size, zw=size
};
VK_LAYOUT_LOCATION(0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;

#define FXAA_EDGE_THRESHOLD 0.125
#define FXAA_EDGE_THRESHOLD_MIN 0.0312
#define FXAA_SUBPIX 0.75

float luma(vec3 c)
{
	return dot(c, vec3(0.299, 0.587, 0.114));
}

void main()
{
	vec2 uv = v_uv;
	vec2 texel = u_texel_size.xy;

	vec3 rgbNW = texture(u_texture, uv + vec2(-1.0, -1.0) * texel).rgb;
	vec3 rgbNE = texture(u_texture, uv + vec2(1.0, -1.0) * texel).rgb;
	vec3 rgbSW = texture(u_texture, uv + vec2(-1.0, 1.0) * texel).rgb;
	vec3 rgbSE = texture(u_texture, uv + vec2(1.0, 1.0) * texel).rgb;
	vec3 rgbM  = texture(u_texture, uv).rgb;

	float lumaNW = luma(rgbNW);
	float lumaNE = luma(rgbNE);
	float lumaSW = luma(rgbSW);
	float lumaSE = luma(rgbSE);
	float lumaM  = luma(rgbM);

	float luma_min = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
	float luma_max = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
	float luma_range = luma_max - luma_min;

	if (luma_range < max(FXAA_EDGE_THRESHOLD_MIN, luma_max * FXAA_EDGE_THRESHOLD))
	{
		o_color = vec4(rgbM, 1.0);
		return;
	}

	// subpixel aliasing test
	float luma_l = (lumaNW + lumaNE + lumaSW + lumaSE) * 0.25;
	float range_l = abs(luma_l - lumaM);
	float blend_l = max(0.0, (range_l / luma_range) - 0.25) * (1.0 / 0.75);
	blend_l = min(blend_l * FXAA_SUBPIX, 1.0);

	vec2 dir;
	dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
	dir.y = ((lumaNW + lumaSW) - (lumaNE + lumaSE));

	float dir_reduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * 0.03125, 1.0 / 128.0);
	float rcp_dir_min = 1.0 / (min(abs(dir.x), abs(dir.y)) + dir_reduce);
	dir = clamp(dir * rcp_dir_min, vec2(-8.0), vec2(8.0)) * texel;

	vec3 rgb_a = 0.5 * (
		texture(u_texture, uv + dir * (1.0 / 3.0 - 0.5)).rgb +
		texture(u_texture, uv + dir * (2.0 / 3.0 - 0.5)).rgb);
	vec3 rgb_b = rgb_a * 0.5 + 0.25 * (
		texture(u_texture, uv + dir * -0.5).rgb +
		texture(u_texture, uv + dir * 0.5).rgb);

	float luma_b = luma(rgb_b);
	vec3 result;
	if (luma_b < luma_min || luma_b > luma_max)
	{
		result = rgb_a;
	}
	else
	{
		result = rgb_b;
	}

	result = mix(result, rgbM, 1.0 - blend_l);

	o_color = vec4(result, 1.0);
}
]]

local rs = {
    Cull = Off,
    ZTest = Always,
    ZWrite = Off,
    SrcBlendMode = One,
    DstBlendMode = Zero,
	CWrite = On,
    Queue = Overlay,
}

local pass = {
    vs = vs,
    fs = fs,
    rs = rs,
	uniforms = {
		{
			name = "PerMaterialFragment",
			binding = 4,
			members = {
				{ name = "u_texel_size", size = 16 },
			},
		},
	},
	samplers = {
		{
			name = "PerMaterialFragment",
			binding = 4,
			samplers = {
				{ name = "u_texture", binding = 0 },
			},
		},
	},
}

return {
    pass
}
