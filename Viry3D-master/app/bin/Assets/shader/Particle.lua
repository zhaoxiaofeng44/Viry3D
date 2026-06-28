local vs = [[
VK_UNIFORM_BINDING(0) uniform PerView
{
	mat4 u_view_matrix;
	mat4 u_projection_matrix;
};
layout(location = 0) in vec4 i_vertex;
layout(location = 2) in vec2 i_uv;
layout(location = 4) in vec3 i_normal; // used as color.rgb
layout(location = 5) in vec4 i_tangent; // used as color.a in x
VK_LAYOUT_LOCATION(0) out vec2 v_uv;
VK_LAYOUT_LOCATION(1) out vec4 v_color;

void main()
{
	gl_Position = i_vertex * u_view_matrix * u_projection_matrix;
	v_uv = i_uv;
	v_color = vec4(i_normal, i_tangent.x);
	vk_convert();
}
]]

local fs = [[
precision highp float;
VK_SAMPLER_BINDING(0) uniform sampler2D u_texture;
VK_UNIFORM_BINDING(4) uniform PerMaterialFragment
{
	vec4 u_color;
};
VK_LAYOUT_LOCATION(0) in vec2 v_uv;
VK_LAYOUT_LOCATION(1) in vec4 v_color;
layout(location = 0) out vec4 o_color;
void main()
{
	vec4 tex = texture(u_texture, v_uv);
	o_color = tex * v_color * u_color;
}
]]

local rs = {
    Cull = Off,
    ZTest = LEqual,
    ZWrite = Off,
    SrcBlendMode = SrcAlpha,
    DstBlendMode = One,
	CWrite = On,
    Queue = Transparent,
}

local pass = {
    vs = vs,
    fs = fs,
    rs = rs,
	uniforms = {
		{
			name = "PerView",
			binding = 0,
			members = {
				{ name = "u_view_matrix", size = 64 },
                { name = "u_projection_matrix", size = 64 },
			},
		},
        {
            name = "PerMaterialFragment",
            binding = 4,
            members = {
                { name = "u_color", size = 16 },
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

return { pass }
