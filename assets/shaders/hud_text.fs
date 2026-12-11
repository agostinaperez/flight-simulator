//Fragment shader del HUD para TEXTO.
in vec2 v_uv;
in vec3 v_color;
in float v_alpha;

layout (binding = 0) uniform sampler2D uFont;   // el atlas de la fuente 5x7

out vec4 FragColor;

void main()
{
    float cobertura = texture(uFont, v_uv).a;   // 1 = tinta, 0 = fondo
    FragColor = vec4(v_color, v_alpha * cobertura);
}
