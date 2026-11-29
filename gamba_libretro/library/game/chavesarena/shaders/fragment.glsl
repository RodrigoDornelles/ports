#version 100
// The texture modulated by the colour (GL_MODULATE), then the alpha test
// (GL_GREATER against u_alpha_ref, -1 without it); u_textured 2 is the
// 2D layer, whose key colour is no pixel.
precision mediump float;
uniform sampler2D u_texture;
uniform float u_textured;
uniform float u_alpha_ref;
uniform vec3 u_key;
varying vec4 v_color;
varying highp vec2 v_texcoord;

void main() {
  vec4 c = v_color;
  if (u_textured > 0.5) {
    vec4 t = texture2D(u_texture, v_texcoord);
    if (u_textured > 1.5 && all(lessThan(abs(t.rgb - u_key), vec3(0.01))))
      discard;
    c *= t;
  }
  if (c.a <= u_alpha_ref)
    discard;
  gl_FragColor = c;
}
