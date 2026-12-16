#version 330 core

in vec4 v_Color;
in vec2 v_TexCoord;

uniform vec4 u_Tint;
uniform sampler2D u_Texture;
uniform int u_HasTexture;

out vec4 FragColor;

void main()
{
    vec4 color = v_Color * u_Tint;
    if (u_HasTexture != 0)
        color *= texture(u_Texture, v_TexCoord);
    FragColor = color;
}
