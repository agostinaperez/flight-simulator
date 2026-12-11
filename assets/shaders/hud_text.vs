// Vertex shader del HUD para TEXTO
// Un texto es N instancias de un MISMO cuadrilatero (dos triangulos). La malla
// base aporta la esquina del cuadrilatero y cada instancia aporta: posicion en pixeles, tamano en pixeles, la esquina
// inferior-izquierda (puede ser otra, pero tengo q ser consistente. yo elegí esa) del glifo dentro del atlas de la fuente (después sumo ancho y alto para encontrar las otras 3), su tamano en UV, el colo y la opacidad.

#version 460 core

layout (location = 0) in vec2 a_corner;    // qué vértice del rectángulo estoy procesando. Va de (0,0) a (1,1). coord relativa, no es posicion de pantalla ni de textura
layout (location = 1) in vec2 a_pos;       // dónde empueza el rectángulo en la pantalla, en pixeles. Acá es esq inferior izq
layout (location = 2) in vec2 a_size;      // tamano del glifo (px)
layout (location = 3) in vec2 a_uv;        // dónde arranca el recortde de la letra dentro del atlas de la fuente, en coordenadas de textura
layout (location = 4) in vec2 a_uv_size;   // tamano del glifo en UV
layout (location = 5) in vec3 a_color;     // color del texto (RGB)
layout (location = 6) in float a_alpha;    // opacidad (por instancia)

uniform mat4 uProj;                        // proyeccion ortografica en pixeles

out vec2 v_uv;
out vec3 v_color;
out float v_alpha;

void main()
{
    // Esquina inferior-izquierda + esquina actual * tamano => posicion del vertice.
    vec2 p = a_pos + a_corner * a_size;
    gl_Position = uProj * vec4(p, 0.0, 1.0);
    v_uv    = a_uv + a_corner * a_uv_size; 
    v_color = a_color;
    v_alpha = a_alpha;
}
