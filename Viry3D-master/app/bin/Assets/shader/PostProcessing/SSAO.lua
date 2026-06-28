-- SSAO post-processing shader
-- Pass 0: Generate AO from depth buffer
-- Pass 1: Bilateral blur horizontal
-- Pass 2: Bilateral blur vertical
-- Pass 3: Composite AO onto scene

local vs_fullscreen = [[
layout(location = 0) in vec4 i_vertex;
layout(location = 2) in vec2 i_uv;
VK_LAYOUT_LOCATION(0) out vec2 v_uv;
void main()
{
	gl_Position = i_vertex;
	v_uv = i_uv;
	vk_convert();
}
]]

local fs_ao = [[
precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_depth_texture;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_ao_params;    // x=radius, y=bias, z=intensity, w=0
	vec4 u_proj_params;  // x=near, y=far, z=width, w=height
};
VK_LAYOUT_LOCATION(0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;

const int KERNEL_SIZE = 16;
const vec3 kernel[16] = vec3[](
	vec3( 0.5381, 0.1856,-0.4319), vec3( 0.1379, 0.2486, 0.4430),
	vec3( 0.3371, 0.5679,-0.0057), vec3(-0.6999,-0.0451,-0.0019),
	vec3( 0.0689,-0.1598,-0.8547), vec3( 0.0560, 0.0069,-0.1843),
	vec3(-0.0146, 0.1402, 0.0762), vec3( 0.0100,-0.1924,-0.0344),
	vec3(-0.3577,-0.5301,-0.4358), vec3(-0.3169, 0.1063, 0.0158),
	vec3( 0.0103,-0.5869, 0.0046), vec3(-0.0897,-0.4940, 0.3287),
	vec3( 0.7119,-0.0154,-0.0918), vec3(-0.0533, 0.0596,-0.5411),
	vec3( 0.0352,-0.0631, 0.5460), vec3(-0.4776, 0.2847,-0.0271)
);

float linearize_depth(float d)
{
	float near = u_proj_params.x;
	float far = u_proj_params.y;
	return near * far / (far - d * (far - near));
}

vec3 hash33(vec2 p)
{
	vec3 p3 = fract(vec3(p.xyx) * vec3(443.8975, 397.2973, 491.1871));
	p3 += dot(p3, p3.yxz + 19.19);
	return fract(vec3((p3.x + p3.y) * p3.z, (p3.x + p3.z) * p3.y, (p3.y + p3.z) * p3.x));
}

void main()
{
	float depth = texture(u_depth_texture, v_uv).r;
	float linear_depth = linearize_depth(depth);

	if (linear_depth > u_proj_params.y * 0.99) { o_color = vec4(1.0); return; }

	float radius = u_ao_params.x / linear_depth;
	float bias = u_ao_params.y;

	vec3 random_vec = hash33(v_uv * vec2(u_proj_params.z, u_proj_params.w)) * 2.0 - 1.0;

	float occlusion = 0.0;
	for (int i = 0; i < KERNEL_SIZE; ++i)
	{
		vec3 sample_dir = reflect(kernel[i], random_vec);
		vec2 sample_uv = v_uv + sample_dir.xy * radius;
		sample_uv = clamp(sample_uv, vec2(0.001), vec2(0.999));

		float sample_depth = linearize_depth(texture(u_depth_texture, sample_uv).r);
		float range_check = smoothstep(0.0, 1.0, radius * 50.0 / abs(linear_depth - sample_depth));
		occlusion += (sample_depth < linear_depth - bias ? 1.0 : 0.0) * range_check;
	}
	occlusion = 1.0 - (occlusion / float(KERNEL_SIZE)) * u_ao_params.z;
	o_color = vec4(vec3(occlusion), 1.0);
}
]]

local fs_blur_h = [[
precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_texture;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_ao_params;
	vec4 u_proj_params;
};
VK_LAYOUT_LOCATION(0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
void main()
{
	vec2 texel = vec2(1.0 / u_proj_params.z, 0.0);
	float result = 0.0;
	float weight_sum = 0.0;
	float center = texture(u_texture, v_uv).r;
	for (int i = -4; i <= 4; ++i)
	{
		float s = texture(u_texture, v_uv + texel * float(i)).r;
		float w = exp(-float(i * i) / 8.0) * (1.0 / (1.0 + abs(s - center) * 100.0));
		result += s * w;
		weight_sum += w;
	}
	o_color = vec4(vec3(result / weight_sum), 1.0);
}
]]

local fs_blur_v = [[
precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_texture;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_ao_params;
	vec4 u_proj_params;
};
VK_LAYOUT_LOCATION(0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
void main()
{
	vec2 texel = vec2(0.0, 1.0 / u_proj_params.w);
	float result = 0.0;
	float weight_sum = 0.0;
	float center = texture(u_texture, v_uv).r;
	for (int i = -4; i <= 4; ++i)
	{
		float s = texture(u_texture, v_uv + texel * float(i)).r;
		float w = exp(-float(i * i) / 8.0) * (1.0 / (1.0 + abs(s - center) * 100.0));
		result += s * w;
		weight_sum += w;
	}
	o_color = vec4(vec3(result / weight_sum), 1.0);
}
]]

local fs_composite = [[
precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_texture;
VK_SAMPLER_BINDING(1) uniform sampler2D u_ao_texture;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_ao_params;
	vec4 u_proj_params;
};
VK_LAYOUT_LOCATION(0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
void main()
{
	vec4 color = texture(u_texture, v_uv);
	float ao = texture(u_ao_texture, v_uv).r;
	color.rgb *= ao;
	o_color = color;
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

local pass_ao = {
    vs = vs_fullscreen,
    fs = fs_ao,
    rs = rs,
	uniforms = {
        {
            name = "PerMaterialFragment",
            binding = 4,
            members = {
                { name = "u_ao_params", size = 16 },
				{ name = "u_proj_params", size = 16 },
            },
        },
	},
	samplers = {
		{
			name = "PerMaterialFragment",
			binding = 4,
			samplers = {
				{ name = "u_depth_texture", binding = 0 },
			},
		},
	},
}

local pass_blur_h = {
    vs = vs_fullscreen,
    fs = fs_blur_h,
    rs = rs,
	uniforms = {
        {
            name = "PerMaterialFragment",
            binding = 4,
            members = {
                { name = "u_ao_params", size = 16 },
				{ name = "u_proj_params", size = 16 },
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

local pass_blur_v = {
    vs = vs_fullscreen,
    fs = fs_blur_v,
    rs = rs,
	uniforms = {
        {
            name = "PerMaterialFragment",
            binding = 4,
            members = {
                { name = "u_ao_params", size = 16 },
				{ name = "u_proj_params", size = 16 },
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

local pass_composite = {
    vs = vs_fullscreen,
    fs = fs_composite,
    rs = rs,
	uniforms = {
        {
            name = "PerMaterialFragment",
            binding = 4,
            members = {
                { name = "u_ao_params", size = 16 },
				{ name = "u_proj_params", size = 16 },
            },
        },
	},
	samplers = {
		{
			name = "PerMaterialFragment",
			binding = 4,
			samplers = {
				{ name = "u_texture", binding = 0 },
				{ name = "u_ao_texture", binding = 1 },
			},
		},
	},
}

return {
    pass_ao,
    pass_blur_h,
    pass_blur_v,
    pass_composite,
}
