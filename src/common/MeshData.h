// Definición de los DATOS de la malla del lado de la CPU.
// Esta parte vive ANTES que cualquier módulo de OpenGL: describe cómo se ven los datos en la memoria RAM, sin tocar la GPU
// Los vértices van INTERLAZADOS ("interleaved"): dentro de cada Vertex, los tres atributos (posición, normal y textura) están uno al lado del otro, en el
// mismo bloque. Cada vértice ocupa 8 floats (pos = 3 + normal = 3 + uv = 2) = 8 * 4 bytes = 32 bytes.
// Ese bloque entrelazado es lo que se sube a la GPU como UN SOLO VBO.
// Mesh y primitives lo usan

#pragma once                         

#include <glm/glm.hpp>   
#include <vector>                     // std::vector: array que crece solo (RAM)

// Vatributos de un vértice.
// El orden de los campos ES el orden en que se guardan en memoria.
struct Vertex {
    glm::vec3 position;               // posición: coordenadas X, Y, Z del vértice
    glm::vec3 normal;                 // normal
    glm::vec2 tex_coords;             // textura: (u, v), el lugar del vértice dentro de la img q se va a mapear al objeto
};                                    // ocupa 32 bytes en memoria. El color es atributo del objeto


// los datos de una malla sin procesar, o sea todo lo que se necesita para subirla a la GPU después.
struct MeshData {
    // Lista de vértices (uno por tupla). En una malla indexada 2 vertices son iguales solo si sus 3 atributos lo son. Sino no
    std::vector<Vertex> vertices;

    // Lista de ÍNDICES: cada 3 números suman un triángulo que "apunta" a los
    // vértices de `vertices`. Los datos de los vértices se escriben una sola vez y los triángulos los referencian
    std::vector<unsigned int> indices;
};                                    