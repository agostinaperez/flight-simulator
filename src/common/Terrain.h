// Módulo generador de la malla del terreno q se genera por programa a partir de un heightmap
// La clase alturas se genera con ruido procedural pero al estar desacoplado de la geometría tranquilamente lo puedo cambiar x
//una fuente de altura corte una q lea una imagen o un archivo de datos

//Se usa malla indexada para no repetir los datos completos de cada vértice pq hay un montón q se comparten, pasa de 240000 a 40400 maso
// Se calcula una normal x vértice, pero no uso como en phong o goudarg que hago promedio de las normales de los poligonos limitrofes
//sino que compara la altura del terreno alrededor de cada vértice para determinar la inclinación y obtener una normal
//perpendicular a esa inclinación

// El bucle de VÉRTICES va `i <= N` (hay N+1 por lado) y el de CELDAS va `i < N`. Confundirlos NO da error pero da índices que apuntan
// fuera del buffer y la malla se deforma
#pragma once     
#include "MeshData.h"         
#include "FastNoiseLite.h"            // la fuente de ruido procedural (header-only)

namespace terreno {

// la fuente de alturas del heightmap. Devuelve la altura YA ESCALADA en unidades de escena (lo que va a la coordenada Y del vértice).
class Alturas {
public:
    // semilla     : fija el ruido (misma semilla = mismo terreno en cada corrida).
    // frecuencia  : cuántos nodos abarca una característica grande (0.01 ≈ 100 nodos).
    // amplitud    : desnivel máximo PEDIDO, en unidades de escena. ATENCIÓN: al
    //               sumar octavas (FBm) la salida se normaliza y en la práctica se usa ~1/3 del rango nominal: pedir ±1.2 da unos ±0.4.
    Alturas(int semilla, float frecuencia, float amplitud);

    // operator(): la altura en el nodo (i, j), ya escalada. Es lo que llama el bucle de la grilla como `altura(i, j)`.
    float operator()(unsigned i, unsigned j) const;

private:
    FastNoiseLite ruido_;   // el generador de ruido (Perlin + octavas FBm)
    float amplitud_;        // el desnivel máximo pedido (escala vertical)
};

// genera la malla INDEXADA del terreno de N x N celda
// alturas devuelve la altura escalada del nodo
// Devuelve un MeshData con (N+1)² vértices (posición + normal + coordenadas de textura) y 6·N² índices, listos para subir a la GPU.
MeshData grid(unsigned N, float separacion, const Alturas& alturas);

// altura interpolada en la misma superficie triangular que generagrid(). Las coordenadas row/column están expresadas en celdas y se acotan al
// borde de la grilla para que el contacto use la geometría visible.
float height_at(unsigned N, const Alturas& alturas, float row, float column);

} 
