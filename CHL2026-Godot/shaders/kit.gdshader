// The players' cloth and gear: every point carries its colour slot (UV2.x) and the shading baked into its folds
// (UV2.y, from the model's build). The colours are the club's kit: a little picture, one pixel per slot (sRGB),
// so one shader paints every sweater design (tools/export_godot.py, data/kits.json).
shader_type spatial;
render_mode diffuse_burley, specular_schlick_ggx;

uniform sampler2D pal : filter_nearest, repeat_disable;
uniform float rough = 0.74;        // cloth: a soft sheen, no hard highlight
uniform float spec = 0.32;
uniform float ao_k = 1.0;          // how much of the baked shading to use
uniform float sheen = 0.18;        // knit fabric catches light at grazing angles

varying float v_slot;
varying float v_ao;

void vertex() {
	v_slot = UV2.x;
	v_ao = UV2.y;
}

void fragment() {
	vec3 c = texelFetch(pal, ivec2(int(v_slot + 0.5), 0), 0).rgb;
	c = pow(c, vec3(2.2));                                   // (the kit's colours are sRGB)
	float ao = mix(1.0, v_ao, ao_k);
	float rim = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 3.0);
	ALBEDO = c * ao * (1.0 + sheen * rim);
	ROUGHNESS = rough;
	SPECULAR = spec;
	AO = ao;
}
