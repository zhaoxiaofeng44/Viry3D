local Chara = require("CharaCommon")

-- Eyes, lashes and brows are alpha-blended decals sitting on the face, so they
-- draw after opaque geometry and must not write depth or they would occlude
-- each other.
local rs = {
	Cull = Off,
	ZTest = LEqual,
	ZWrite = Off,
	SrcBlendMode = SrcAlpha,
	DstBlendMode = OneMinusSrcAlpha,
	CWrite = On,
	Queue = Geometry + 1,
	LightMode = Forward,
}

local pass = {
	vs = Chara.vs,
	fs = Chara.transparent_fs,
	rs = rs,
	uniforms = Chara.uniforms,
	samplers = Chara.texture_samplers,
}

return {
	pass
}
