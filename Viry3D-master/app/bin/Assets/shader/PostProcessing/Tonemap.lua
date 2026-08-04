-- HDR tonemapping + color grading post shader
-- ACES fitted tonemap, exposure, saturation/contrast, vignette, film grain, chromatic aberration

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
	vec4 u_grade_params;   // x=exposure, y=saturation, z=contrast, w=vignette
	vec4 u_grade_params2;  // x=grain, y=chromatic_aberration, z=time, w=0
};
VK_LAYOUT_LOCATION(0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;

vec3 aces_tonemap(vec3 x)
{
	float a = 2.51;
	float b = 0.03;
	float c = 2.43;
	float d = 0.59;
	float e = 0.14;
	return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

float hash(vec2 p)
{
	return fract(sin(dot(p, vec2(12.9898, 78.233))) * 43758.5453);
}

void main()
{
	float exposure = u_grade_params.x;
	float saturation = u_grade_params.y;
	float contrast = u_grade_params.z;
	float vignette = u_grade_params.w;
	float grain = u_grade_params2.x;
	float ca_amount = u_grade_params2.y;
	float time = u_grade_params2.z;

	vec2 uv = v_uv;
	vec2 center = uv - 0.5;
	float r2 = dot(center, center);

	// chromatic aberration: radial offset per channel
	vec3 hdr;
	if (ca_amount > 0.0)
	{
		vec2 ca_offset = center * r2 * ca_amount;
		hdr.r = texture(u_texture, uv + ca_offset).r;
		hdr.g = texture(u_texture, uv).g;
		hdr.b = texture(u_texture, uv - ca_offset).b;
	}
	else
	{
		hdr = texture(u_texture, uv).rgb;
	}

	hdr *= exposure;

	vec3 ldr = aces_tonemap(hdr);

	// saturation around luma pivot
	float luma = dot(ldr, vec3(0.2126729, 0.7151522, 0.0721750));
	ldr = mix(vec3(luma), ldr, saturation);

	// contrast around 0.5
	ldr = (ldr - 0.5) * contrast + 0.5;

	// vignette
	ldr *= 1.0 - vignette * smoothstep(0.15, 0.65, r2);

	// film grain
	if (grain > 0.0)
	{
		ldr += (hash(uv * vec2(1920.0, 1080.0) + vec2(time * 60.0, time * 17.0)) - 0.5) * grain;
	}

	o_color = vec4(clamp(ldr, 0.0, 1.0), 1.0);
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
				{ name = "u_grade_params", size = 16 },
				{ name = "u_grade_params2", size = 16 },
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
