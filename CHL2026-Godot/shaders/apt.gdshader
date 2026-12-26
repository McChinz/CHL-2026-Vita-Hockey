// The apartment's surfaces (scripts/apt): Godot's own light - the bulbs, the sun through the windows - on a
// material from assets/apt (its colour and roughness, its normal map) tinted by the vertex colour (sRGB: what
// you picked), with the light that reaches each corner: the vertex colour's alpha (the bottoms of things, the
// creases), and for the room itself pictures of the floor plan (ao_w the walls, ao_f the furniture, blurred).
shader_type spatial;
render_mode blend_mix, depth_draw_opaque, cull_back, diffuse_burley, specular_schlick_ggx;

uniform sampler2D tex : source_color, hint_default_white, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D ntex : hint_normal, filter_linear_mipmap_anisotropic, repeat_enable;
uniform float uv_k = 1.0;          // (texture repeats per foot)
uniform float nk = 1.0;            // (how strong its bumps)
uniform float rough_k = 1.0;       // (roughness: the texture's alpha times this, plus rough_add)
uniform float rough_add = 0.0;
uniform float metal = 0.0;
uniform float spec = 0.5;
uniform float tex_mix = 1.0;
uniform vec4 tint : source_color = vec4(1.0);   // (one colour for a whole mesh: the banner's numbers)       // (how much of the texture's own shading shows: 0 the tint alone)
uniform int ao_mode = 0;           // 0 the vertex's own; 1 a floor; 2 a wall; 3 a ceiling
uniform sampler2D ao_w : hint_default_white, filter_linear, repeat_disable;   // (the walls)
uniform sampler2D ao_f : hint_default_white, filter_linear, repeat_disable;   // (the furniture)
uniform vec2 ao_size = vec2(34.0, 26.0);   // (the floor plan's size, feet)
uniform float ceil_z = 9.0;

varying vec3 g;    // (where, in the game's feet: x, y across, z up)
varying vec3 gn;

vec3 lin(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }

void vertex() {
	vec3 w = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; g = vec3(w.x, -w.z, w.y);
	vec3 n = normalize((MODEL_MATRIX * vec4(NORMAL, 0.0)).xyz); gn = vec3(n.x, -n.z, n.y);
}

void fragment() {
	vec2 uv = UV * uv_k;
	vec4 t = texture(tex, uv);
	vec3 base = lin(COLOR.rgb) * tint.rgb * mix(vec3(1.0), t.rgb, tex_mix);
	float ao = COLOR.a;
	if (ao_mode > 0) {
		vec2 m = g.xy;
		if (ao_mode == 2) m += gn.xy * 0.45;   // (a wall: the floor just in front of it)
		float wall = texture(ao_w, m / ao_size).r, furn = texture(ao_f, m / ao_size).r;
		if (ao_mode == 1) ao *= mix(1.0, wall, 0.75) * mix(1.0, furn, 0.85);
		else if (ao_mode == 2) {
			float up = 1.0 - smoothstep(0.0, 3.2, g.z);
			ao *= mix(1.0, wall, 0.55) * mix(1.0, furn, 0.7 * up);
			ao *= mix(0.72, 1.0, smoothstep(0.0, 0.9, g.z)) * mix(0.8, 1.0, smoothstep(0.0, 0.8, ceil_z - g.z));   // (where it meets the floor, the ceiling)
		} else ao *= mix(1.0, wall, 0.7);
	}
	ALBEDO = base * mix(1.0, ao, 0.35);
	ROUGHNESS = clamp(t.a * rough_k + rough_add, 0.03, 1.0);
	METALLIC = metal;
	SPECULAR = spec;
	NORMAL_MAP = texture(ntex, uv).rgb;
	NORMAL_MAP_DEPTH = nk;
	AO = ao;
	AO_LIGHT_AFFECT = 0.45;
}
