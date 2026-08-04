-- PBR character shader (GGX + IBL + PCF shadow + optional SSS / rim / HDR).
-- Implementation shared via PBR_Common.lua; see that file for the GLSL.

local c = require("PBR_Common")

local pass = {
    vs = c.vs,
    fs = c.fs,
    rs = c.rs,
	uniforms = c.uniforms,
	samplers = c.samplers,
}

-- return pass array
return {
    pass
}
