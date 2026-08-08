local Chara = require("CharaCommon")

-- Hair is opaque with an alpha-tested silhouette, so it stays in the opaque
-- queue and keeps depth writes; two-sided because the cards are single-sided.
local rs = {
	Cull = Off,
	ZTest = LEqual,
	ZWrite = On,
	SrcBlendMode = One,
	DstBlendMode = Zero,
	CWrite = On,
	Queue = Geometry,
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
