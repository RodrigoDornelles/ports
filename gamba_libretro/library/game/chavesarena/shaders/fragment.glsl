#version 100
// The texture modulated by the colour (GL_MODULATE), then the alpha test
// (GL_GREATER against u_alpha_ref, -1 without it).
precision mediump float;
uniform sampler2D u_texture;
uniform float u_textured;
uniform float u_alpha_ref;
varying vec4 v_color;
varying vec2 v_texcoord;

void main() {
  vec4 c = v_color;
  if (u_textured > 0.5)
    c *= texture2D(u_texture, v_texcoord);
  if (c.a <= u_alpha_ref)
    discard;
  gl_FragColor = c;
}
