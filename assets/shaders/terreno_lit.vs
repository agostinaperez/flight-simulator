#version 460 core

layout (location = 0) in vec3 aPos;        // posición del vértice (espacio modelo)
layout (location = 1) in vec3 aNormal;     // normal del vértice (espacio modelo)
layout (location = 2) in vec2 aTexCoord;   // coordenadas de textura

uniform mat4 uModel;                       // modelo -> mundo
uniform mat4 uView;                        // mundo -> cámara
uniform mat4 uProjection;                  // cámara -> clip
uniform float uTeselas;                    // repeticiones de la textura sobre la malla

out vec3 vPosMundo;                        // posición del fragmento, en mundo
out vec3 vNormalMundo;                     // normal del fragmento, en mundo
out vec2 vTexCoord;                        // coordenada de textura

void main()
{
    // Los vertices de la grilla estan en local; uModel los lleva al mundo.
    vec4 posMundo = uModel * vec4(aPos, 1.0);
    vPosMundo = posMundo.xyz;

    // La normal en mundo. El terreno tiene escalado uniforme, así que la  matriz de modelo de la parte superior izquierda 3x3 alcanza para rotarla
   //si no hiciera el mat3, tendría toda la matriz pero estaría manteniendo la parte de la traslación
    vNormalMundo = mat3(uModel) * aNormal;

    vTexCoord = uTeselas * aTexCoord;      // [0,1] -> [0, uTeselas]

    gl_Position = uProjection * uView * posMundo;
}
