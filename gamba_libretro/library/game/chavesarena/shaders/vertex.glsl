#version 100
// OpenGL 1.1's fixed pipeline as Chaves Arena used it (platform/opengl/):
// one light, per vertex, with the default local viewer at infinity; without
// lighting, the colour given.
attribute vec3 a_position;
attribute vec4 a_color;
attribute vec2 a_texcoord;
attribute vec3 a_normal;
uniform mat4 u_modelview;
uniform mat4 u_projection;
uniform float u_lighting;
uniform vec4 u_scene_ambient;
uniform vec4 u_light_position;
uniform vec4 u_light_ambient;
uniform vec4 u_light_diffuse;
uniform vec4 u_light_specular;
uniform vec4 u_material_ambient;
uniform vec4 u_material_diffuse;
uniform vec4 u_material_specular;
uniform vec4 u_material_emission;
uniform float u_shininess;
varying vec4 v_color;
varying highp vec2 v_texcoord;

void main() {
  vec4 eye = u_modelview * vec4(a_position, 1.0);
  gl_Position = u_projection * eye;
  v_texcoord = a_texcoord;
  if (u_lighting < 0.5) {
    v_color = a_color;
    return;
  }
  vec3 n = normalize((u_modelview * vec4(a_normal, 0.0)).xyz);
  vec3 l = u_light_position.w == 0.0 ? normalize(u_light_position.xyz)
                                     : normalize(u_light_position.xyz - eye.xyz);
  float d = max(dot(n, l), 0.0);
  float s = 0.0;
  if (d > 0.0) {
    float nh = max(dot(n, normalize(l + vec3(0.0, 0.0, 1.0))), 0.0);
    s = u_shininess > 0.0 ? pow(nh, u_shininess) : 1.0;
  }
  vec3 c = u_material_emission.rgb + u_scene_ambient.rgb * u_material_ambient.rgb
         + u_light_ambient.rgb * u_material_ambient.rgb
         + d * u_light_diffuse.rgb * u_material_diffuse.rgb
         + s * u_light_specular.rgb * u_material_specular.rgb;
  v_color = vec4(clamp(c, 0.0, 1.0), u_material_diffuse.a);
}
