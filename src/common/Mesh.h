
//mesh vive en la GPU y, a partir de un MeshData, la función load() crea el VBO, EBO y VAO y los sube a la placa
//el meshdata llena los vectores, el mesh los sube, los dibuja, y se encarga de q se liberen bien
#pragma once   
#include "MeshData.h" 


// el constructor no hace nada; load() crea los objetos en la GPU; el destructor (o clear()) los libera; mover transfiere la propiedad.
class Mesh {
public:
    // Constructor por defecto: crea un objeto VACÍO (sin nombres de GPU)
    Mesh() = default;

    // Destructor: llama a clear() y libera lo que este objeto posee
    // glDelete* vive acá, nada afuera de esta clase debe borrar GPU
    ~Mesh();

    // Copiar NO existe pq si dos Mesh tuvieran los mismos enteros, el borrado de alguno
    // generaría un borrado doble. "= delete" lo prohíbe.
    Mesh(const Mesh&) = delete;                                  // constructor copia, borrado
    Mesh& operator=(const Mesh&) = delete;                       // asignación copia, borrada

    // Mover SÍ existe, transfiere la propiedad del objeto de origen al nuevo
    // el && permite "robar" los recursos internos tipo punteros de un objeto temporal
    Mesh(Mesh&& other) noexcept;                                 // constructor por movimiento
    Mesh& operator=(Mesh&& other) noexcept;                      // asignación por movimiento

    // load crea VAO, VBO y EBO, sube la lista de vértices (un buffer entrelazado) y la de índices.
    // Conecta el EBO a la ranura dedicada del VAO,configura los tres atributos: 0=posición, 1=normal, 2=textura
    // Guarda en count_ la cantidad de índices.
    // Si la malla ya tenía datos cargados, los libera primero (clear() interno).
    void load(const MeshData& data);

    //si llamo a clear() 2 veces no pasa na, pq clear borra y pone en 0, si llamo de nuevo ve 0 y no borra nada
    void clear(void);

    // vao: devuelve el nombre (entero) del VAO para usarlo al dibujar
    unsigned int vao(void) const { return vao_; }                // el VAO de esta malla

    // count: cuántos INDICES hay que dibujar (glDrawElements)
    int count(void) const { return count_; }                     // cantidad de índices

private:
    // Los tres nombres (nombres = enteros) de los objetos en la GPU. "= 0U" en la declaración = si no se carga nada, quedan en cero. Cero en
    // OpenGL significa "no hay objeto", y glDelete* con cero no hace nada.
    unsigned int vao_ {0U};        // Vertex Array Object: el "manual" de lectura
    unsigned int vbo_ {0U};        // Vertex Buffer Object: bytes de los vértices
    unsigned int ebo_ {0U};        // Element Buffer Object: bytes de los índices
    int count_ {0};                // cantidad de índices a dibujar (decisión [1])
}; 