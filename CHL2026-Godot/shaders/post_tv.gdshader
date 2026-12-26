// The broadcast look (broadcast.gd), over the game's 3D as it goes on screen - in a game only (on): the menus' 3D keeps
// its own see-through edges.
//   depth of field  how far behind what the camera's on each point is, the frame's alpha says (dof.gdshader's veils:
//                   1 in focus, less the farther back): there the frame gives way to its blurred copies, the quarter
//                   size first, then the eighth - strong on a close-up, the far stands only just soft on the wide shot
//   glow            the LED boards and the lamps (post_blur's bright pass) bled softly round themselves
//   the TV's grade  a little more colour, a gentle S curve, crisp detail (the frame pushed off its blur), a faint
//                   falloff to the corners (and for a goal, a red pulse round the edges while the lamp's lit)
shader_type canvas_item;
render_mode blend_mix;

global uniform vec4 chl_lamp;   // the lit goal lamp (nat_fx.gd): w how bright

uniform sampler2D dof1 : filter_linear, repeat_disable;    // the frame blurred, a quarter the size
uniform sampler2D dof2 : filter_linear, repeat_disable;    // and an eighth
uniform sampler2D glow1 : filter_linear, repeat_disable;   // what glows, blurred (a quarter, an eighth)
uniform sampler2D glow2 : filter_linear, repeat_disable;
uniform float on = 0.0;
uniform float dof = 0.0;        // how strong (0: none)
uniform float soft = 0.0;       // everything out of focus (the Be a Pro apartment behind its phone: no veils there)
uniform float glow = 0.45;
uniform float sharpen = 0.22;

void fragment() {
	vec4 s = texture(TEXTURE, UV);
	if (on < 0.5) { COLOR = s; }
	else {
		vec3 b1 = texture(dof1, UV).rgb;
		vec3 c = s.rgb + (s.rgb - b1) * sharpen;   // (broadcast crispness)
		float b = max(dof * clamp((1.0 - s.a) / (1.0 - pow(0.8, 6.0)), 0.0, 1.0), soft);
		c = mix(c, b1, smoothstep(0.0, 0.6, b));
		if (b > 0.45) {   // (the eighth-size copy read at four points round this one: smooth, not blocky, blown up)
			vec2 t = 0.5 / vec2(textureSize(dof2, 0));
			vec3 b2 = (texture(dof2, UV + vec2(t.x, t.y)).rgb + texture(dof2, UV + vec2(-t.x, t.y)).rgb + texture(dof2, UV + vec2(t.x, -t.y)).rgb + texture(dof2, UV - t).rgb) * 0.25;
			c = mix(c, b2, smoothstep(0.45, 1.0, b));
		}
		vec3 g = texture(glow1, UV).rgb * 0.55 + texture(glow2, UV).rgb * 0.75;
		c = c + g * glow * (1.0 - c * 0.5);
		float l = dot(c, vec3(0.299, 0.587, 0.114));
		c = mix(vec3(l), c, 1.07);
		c = clamp(c, 0.0, 1.0); c = mix(c, c * c * (3.0 - 2.0 * c), 0.2);
		vec2 q = UV - 0.5; c *= 1.0 - 0.3 * dot(q, q);   // (the corners a little darker: the eye goes to the middle)
		c = mix(c, vec3(0.43, 0.016, 0.024), smoothstep(0.18, 0.62, length(q * vec2(1.0, 1.25))) * 0.2 * chl_lamp.w);   // (a goal: a red pulse round the edges)
		COLOR = vec4(clamp(c, 0.0, 1.0), s.a > 0.002 ? 1.0 : 0.0);
	}
}
