-- Motion Blur post-processing shader
-- Pass 0: Velocity-based directional blur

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

local fs_blur = [[
precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_texture;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_blur_params;  // x=strength, y=samples, z=0, w=0
	vec4 u_velocity;     // xy=screen-space velocity direction
};
VK_LAYOUT_LOCATION(0) in vec2 v_uv;
layout(location = 0) out vec4 o_color;
void main()
{
	vec2 velocity = u_velocity.xy * u_blur_params.x;
	int samples = int(u_blur_params.y);
	if (samples < 2) samples = 2;
	if (samples > 16) samples = 16;

	vec4 result = vec4(0.0);
	float total_weight = 0.0;
	for (int i = 0; i < samples; ++i)
	{
		float t = (float(i) / float(samples - 1)) - 0.5;
		vec2 offset = velocity * t;
		float w = 1.0 - abs(t) * 1.5;
		if (w < 0.1) w = 0.1;
		result += texture(u_texture, v_uv + offset) * w;
		total_weight += w;
	}
	o_color = result / total_weight;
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

local pass_blur = {
    vs = vs_fullscreen,
    fs = fs_blur,
    rs = rs,
	uniforms = {
        {
            name = "PerMaterialFragment",
            binding = 4,
            members = {
                { name = "u_blur_params", size = 16 },
				{ name = "u_velocity", size = 16 },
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

return { pass_blur }
