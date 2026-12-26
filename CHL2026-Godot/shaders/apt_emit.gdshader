// What gives off light in the apartment (scripts/apt): bulbs, screens, LED strips, neon, the city through the
// windows. Unlit: the vertex colour (sRGB) times its picture, times how bright (on: its switch, fading).
// mode 0 the colour; 1 a picture (a flat screen); 2 a picture through an old tube (lines, a curve, its glow);
// 3 the city outside (a touch of haze toward the bottom). The glow's camera (broadcast.gd) gets its own copy.
shader_type spatial;
render_mode unshaded, cull_back, shadows_disabled, fog_disabled;

uniform sampler2D tex : source_color, hint_default_white, filter_linear_mipmap, repeat_enable;
uniform int mode = 0;
uniform float k = 1.0;
uniform float on = 1.0;
uniform float off_k = 0.18;   // (switched off: this much of its colour - a dark bulb, a dead screen)
uniform vec3 off_col = vec3(0.0);

vec3 lin(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }

void fragment() {
	vec2 uv = UV;
	vec3 c = lin(COLOR.rgb);
	if (mode == 1 || mode == 2) {
		if (mode == 2) { vec2 q = uv * 2.0 - 1.0; q *= 1.0 + 0.06 * dot(q, q); uv = q * 0.5 + 0.5; }
		vec3 p = texture(tex, clamp(uv, 0.0, 1.0)).rgb;
		if (mode == 2) { p *= 0.78 + 0.22 * sin(uv.y * 900.0); p *= 0.86 + 0.14 * smoothstep(0.0, 0.12, fract(uv.y + TIME * 0.11));   // (the picture rolls) p = mix(p, vec3(dot(p, vec3(0.3, 0.55, 0.15))) * vec3(0.9, 1.05, 0.95), 0.25);
			vec2 q = uv * 2.0 - 1.0; p *= smoothstep(1.05, 0.7, max(abs(q.x), abs(q.y))); }
		else { vec2 q = uv * 2.0 - 1.0; p *= 1.0 - 0.12 * dot(q, q); }
		c *= p;
	} else if (mode == 3) {
		vec3 p = texture(tex, uv).rgb; c *= p;
	}
	ALBEDO = mix(lin(off_col) + c * off_k, c, on) * k;
}
