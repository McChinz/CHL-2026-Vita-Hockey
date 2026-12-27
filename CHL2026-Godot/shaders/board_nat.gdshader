// The centre-hung scoreboard's screens and LED rings (nat_arena.gd _scoreboard): the picture nat_board.gd draws, lit
// by itself, a little brighter than the arena round it, and close up its LEDs - a fine grid of them, each picture pixel
// a light with dark between (only once they're bigger than a pixel on the screen, so far off it's a clean picture).
shader_type spatial;
render_mode unshaded, cull_disabled, skip_vertex_transform, shadows_disabled, fog_disabled;

#include "res://shaders/chl.gdshaderinc"

uniform sampler2D pic : filter_linear, repeat_enable;
uniform float bright = 1.08;

varying vec3 vw;
varying float vD;

void vertex() {
	vw = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	vec4 p = chl_pos(vw); vD = p.w;
	p.y *= sign(PROJECTION_MATRIX[1][1]); p.z = -p.z;
	POSITION = p;
}

void fragment() {
	vec3 c = texture(pic, UV).rgb;
	vec2 g = UV * vec2(512.0, 256.0); vec2 f = abs(fract(g) - 0.5);
	float px = max(length(dFdx(g)), length(dFdy(g)));
	float led = 0.74 + 0.26 * smoothstep(0.5, 0.3, max(f.x, f.y));
	c *= mix(led, 1.0, smoothstep(0.05, 0.16, px)) * bright;
	ALBEDO = chl_grade(c, vD);
}
