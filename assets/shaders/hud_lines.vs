// Cada instancia aporta los dos extremos de su linea y su opacidad.
// gl_VertexID permite elegir el extremo para cada uno de los dos vertices.

#version 460 core

//en cada cuadro, main toma el estado del avión y los guarda en HudState. En cada cuadro, x arriba del mundo, hago Hud.draw 
//antes de llamar a la gpu, c++ calcula q líneas forman los instrumentos (se llama a Hud.cpp, y ese llama a HudGeometry)
//C++ manda a la GPU los extremos de cada línea, y la opacidad. Recién ahí entra este archivo!! recibe los dos extremos y calcula la
//posición para dibujarlos

layout (location = 0) in vec4 a_line;      // x0, y0, x1, y1 (una instancia por linea)
layout (location = 1) in float a_alpha;    // opacidad de la linea (por instancia)

uniform mat4 uProj;                        // proyeccion ortografica en pixeles

out float v_alpha;                         // llega al fragment shader

void main()
{
    // La llamada de dibujo genera dos vertices: ID 0 = inicio, ID 1 = fin.
    vec2 p = (gl_VertexID == 0) ? a_line.xy : a_line.zw;
    v_alpha = a_alpha;
    gl_Position = uProj * vec4(p, 0.0, 1.0);
}
