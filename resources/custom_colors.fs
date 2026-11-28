#version 330
in vec2 fragTexCoord;
in vec4 fragColor;
out vec4 finalColor;

uniform vec4 transform_vec_r;
uniform vec4 transform_vec_g;
uniform vec4 transform_vec_b;
uniform vec4 transform_vec_a;
uniform sampler2D texture0;


void main(){
    vec4 pdf_color = vec4(texture(texture0, fragTexCoord).rgb, 1);
    mat4 transform_matrix = transpose(mat4(transform_vec_r, transform_vec_g, transform_vec_b, transform_vec_a));
    vec3 resulting_unclamped_color = (transform_matrix * pdf_color).rgb;
    finalColor = vec4(clamp(resulting_unclamped_color, vec3(0.0, 0.0, 0.0), vec3(1.0, 1.0, 1.0)), 1.0);
}
