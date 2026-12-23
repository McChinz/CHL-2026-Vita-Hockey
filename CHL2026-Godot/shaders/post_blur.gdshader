// The broadcast look's blurs (broadcast.gd): a SubViewport a quarter or an eighth the screen's size, its picture the
// frame (or the last blur) drawn smaller through a soft 5 x 5 gaussian - for the depth of field, plain; for the glow,
// only what shines: the LED boards' bright, deep colours - not the ice and its paint, not a white sweater.
shader_type canvas_item;
render_mode blend_disabled;

uniform float spread = 1.5;     // the taps' spacing, in the source's pixels
uniform float bright = 0.0;     // 1: keep only what glows (the first glow step)

float glows(vec3 c) {
	float mx = max(c.r, max(c.g, c.b)), mn = min(c.r, min(c.g, c.b)), sat = mx > 0.001 ? (mx - mn) / mx : 0.0;
	return smoothstep(0.84, 0.94, mx) * smoothstep(0.5, 0.8, sat);
}

void fragment() {
	vec3 s = vec3(0.0); float ws = 0.0;
	for (int j = -2; j <= 2; j++) for (int i = -2; i <= 2; i++) {
		float w = exp(-float(i * i + j * j) / 4.5);
		vec3 c = texture(TEXTURE, UV + vec2(float(i), float(j)) * TEXTURE_PIXEL_SIZE * spread).rgb;
		if (bright > 0.5) c *= glows(c);
		s += c * w; ws += w;
	}
	COLOR = vec4(s / ws, 1.0);
}
