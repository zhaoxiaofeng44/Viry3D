local Chara = require("CharaCommon")

local rs = {
	Cull = Back,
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
	fs = Chara.skin_fs,
	rs = rs,
	uniforms = Chara.uniforms,
	samplers = Chara.skin_samplers,
}

return {
	pass
}
