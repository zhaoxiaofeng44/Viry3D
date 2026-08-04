-- PBR character shader with inverted-hull outline.
-- Pass 0: back-facing hull expanded along normals, flat outline color (LightMode None = drawn once).
-- Pass 1: the standard PBR forward pass from PBR_Common.
-- Material properties: u_outline_params (x = width, world units), u_outline_color.

local c = require("PBR_Common")

local outline_rs = {
    Cull = Front,
    ZTest = LEqual,
    ZWrite = On,
    SrcBlendMode = One,
    DstBlendMode = Zero,
	CWrite = On,
    Queue = Geometry,
	LightMode = None,
}

local outline_pass = {
    vs = c.outline_vs,
    fs = c.outline_fs,
    rs = outline_rs,
	uniforms = {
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
				{ name = "u_outline_params", size = 16 },
			},
		},
		{
			name = "PerMaterialFragment",
			binding = 4,
			members = {
				{ name = "u_outline_color", size = 16 },
			},
		},
	},
	samplers = {
	},
}

local pass = {
    vs = c.vs,
    fs = c.fs,
    rs = c.rs,
	uniforms = c.uniforms,
	samplers = c.samplers,
}

-- outline first so the hull sits behind the body pass
return {
    outline_pass,
    pass
}
