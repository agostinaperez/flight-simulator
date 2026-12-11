// Aca SI se toca OpenGL. El dibujo usa 2 llamadas instanciadas:
// LINEAS  : un VBO con N instancias
//               glDrawArraysInstanced(GL_LINES, 0, 2, N) genera los 2 vertices.
// TEXTO   : un VBO con un cuadrilatero de 6 vertices + un VBO con N glifos
//               (pos, tamano, UV, color, alfa). glDrawArraysInstanced(GL_TRIANGLES, 0, 6, N).
#include "Hud.h"

#include <glad/gl.h>       // funciones DSA de buffers y dibujo instanciado
#include <glm/gtc/matrix_transform.hpp>  // glm::ortho
#include <cstddef>         // offsetof (offsets de atributos)
#include <iostream>        // std::cout (reporte)

namespace {

// Registro de una instancia de linea. Un vec4 (origen/fin) seguido de un float (alfa). 20 bytes, sin relleno.
struct InstanciaLinea {
    glm::vec4 linea;   // x0, y0, x1, y1 (px)
    float     alpha; 
};
static_assert(sizeof(InstanciaLinea) == 20, "InstanciaLinea debe ocupar 20 bytes");

// Registro de un glifo. 12 floats = 48 bytes, sin relleno.
struct InstanciaGlifo {
    glm::vec2 pos;      // esquina inferior-izquierda (px)
    glm::vec2 size;     // tamano (px)
    glm::vec2 uv;       // UV inferior-izquierda
    glm::vec2 uv_size;  // tamano en UV
    glm::vec3 color;    // color del texto
    float     alpha;    // opacidad
};
static_assert(sizeof(InstanciaGlifo) == 48, "InstanciaGlifo debe ocupar 48 bytes");

// Seis vertices del cuadrilatero unidad para el texto; se suben una vez en init.
const glm::vec2 kCuadrilatero[] = {
    glm::vec2(0.0f, 0.0f),
    glm::vec2(1.0f, 0.0f),
    glm::vec2(1.0f, 1.0f),
    glm::vec2(0.0f, 0.0f),
    glm::vec2(1.0f, 1.0f),
    glm::vec2(0.0f, 1.0f),
};

}

Hud::~Hud() {
    clear();
}

// compila shaders, arma el atlas y crea los VAO/VBO
bool Hud::init(const ShaderSource& fuente_lineas, const ShaderSource& fuente_texto) {
    clear();                          // por si se llama dos veces

    // Los fragment shaders no traen #version asi q se concatena la linea de version adelante.
    const std::string version = "#version 460 core\n";
    const bool ok = shader_lineas_.compile_from_sources(
                        fuente_lineas.vs, {version, fuente_lineas.fs}) &&
                    shader_texto_.compile_from_sources(
                        fuente_texto.vs, {version, fuente_texto.fs});
    if (!ok) {
        clear();
        return false;
    }

    // Ubicaciones de uniform
    loc_lineas_proj_  = shader_lineas_.loc("uProj");
    loc_lineas_color_ = shader_lineas_.loc("uColor");
    loc_texto_proj_   = shader_texto_.loc("uProj");

    // Atlas de la fuente. load_2d genera mipmaps y usa GL_REPEAT (pensado para el terreno); aca se corrigen a NEAREST + CLAMP para texto nítido.
    //a este atlas_ ya lo declaré en el Hud.h
    atlas_.load_2d(hud::build_atlas());
    atlas_.set_filters(GL_NEAREST, GL_NEAREST); //al ampliar o reducir la rextura, toma el pixel + cercano sin mezclarlo con los vecinos
    atlas_.set_wrap(GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE, GL_CLAMP_TO_EDGE); //no repito la texutura si es que la lectura llega a su borde. Eso se haría en el pasto ponele

    // Para las líneas...
    glCreateVertexArrays(1, &lineas_vao_);  //creo el vao y lo guardo en lineas_vao_
    // Creo el buffer con los datos particulares de cada linea (sus extremos y la opacidad)
    glCreateBuffers(1, &lineas_instancias_);

    // le digo al vao q el buffer de lineas instancias se lee desde la ranura 0. no cargo los datos todavía, eso en draw
    glVertexArrayVertexBuffer(lineas_vao_, 0, lineas_instancias_, 0, sizeof(InstanciaLinea));

    // describo el atributo 0 q definí en el vertex shader (a_line), un vec4 con componentes x0,y0,x1,y1
    glVertexArrayAttribFormat(lineas_vao_, 0, 4, GL_FLOAT, GL_FALSE,offsetof(InstanciaLinea, linea)); //calculo donde arranca el campo linea dentro de instancialinea
    glVertexArrayAttribBinding(lineas_vao_, 0, 0); //conecto attr 0 con ranura 0
    glEnableVertexArrayAttrib(lineas_vao_, 0); //habilito el atributo
    glVertexArrayBindingDivisor(lineas_vao_, 0, 1); //configuro la ranura para avanzar 1 vez x instancia, así los 2 vértice de una misma línea reciben sus 4 mismos valores
    //el shader usa glVertexID para decidir cuál de los dos extremos dibuja

    // atributo 1 es opacidad,
    glVertexArrayAttribFormat(lineas_vao_, 1, 1, GL_FLOAT, GL_FALSE,offsetof(InstanciaLinea, alpha));
    glVertexArrayAttribBinding(lineas_vao_, 1, 0);
    glEnableVertexArrayAttrib(lineas_vao_, 1);

    // Ahora la parte de texto!!
    glCreateVertexArrays(1, &texto_vao_); //creo el vao para el dibujo de texto
    //creo dos vbo, uno guarda las esquinas del cuadrilátero q se reutiliza para cada caracter, y el otro los datos particulares de cada caracter
    glCreateBuffers(1, &texto_esquinas_);
    glCreateBuffers(1, &texto_instancias_);

    //copia los 6 vértices de kcuadrilatero al vbo, esos 6 puntos forman 2 triángulos q = rectangulo. Siempre tiene la misma forma x ende es est+atico
    glNamedBufferData(texto_esquinas_, sizeof(kCuadrilatero), kCuadrilatero, GL_STATIC_DRAW);
    //conecto las esquinas a la ranura 0, cada vértice es un vec2 con x e y
    glVertexArrayVertexBuffer(texto_vao_, 0, texto_esquinas_, 0, sizeof(glm::vec2));
    //conecto las instancias de c glifo a la ranura 1
    glVertexArrayVertexBuffer(texto_vao_, 1, texto_instancias_, 0, sizeof(InstanciaGlifo));

    // el atributo 0 q definí en el shader (a_corner), con 2 float x vértice. El 0 al último hace q arranque al inicio de c elementos del vbo
    glVertexArrayAttribFormat(texto_vao_, 0, 2, GL_FLOAT, GL_FALSE, 0);
    glVertexArrayAttribBinding(texto_vao_, 0, 0); //conecto a ranura 0
    glEnableVertexArrayAttrib(texto_vao_, 0);
    glVertexArrayBindingDivisor(texto_vao_, 0, 0); //configuro q avance por CADA VÉRTICE, así se leen sucesivamente las 6 esquinas (porque las esquinas sí cambian en cada vértice. en los otros atributos como color y etc sí puedo usar divisor 1)

    //o sea divisor 0-> una vez x cada vértice dentro de una instancia. Divisor 1-> una vez x instancia, cada vértice usa los mismos datos

    // atributos 1al 6
    struct Atributo { unsigned int loc; int comp; std::size_t off; }; //cada atributo tiene un numero, una cantidad de valores, y un offset
    const Atributo atributos[] = {
        {1U, 2, offsetof(InstanciaGlifo, pos)},
        {2U, 2, offsetof(InstanciaGlifo, size)},
        {3U, 2, offsetof(InstanciaGlifo, uv)},
        {4U, 2, offsetof(InstanciaGlifo, uv_size)},
        {5U, 3, offsetof(InstanciaGlifo, color)},
        {6U, 1, offsetof(InstanciaGlifo, alpha)},
    };

    //recorro la lista, y por cada uno le digo como leerlo. Los guardo a todos en la ranura 1 y clavo divisor 1
    for (const Atributo& at : atributos) {
        glVertexArrayAttribFormat(texto_vao_, at.loc, at.comp, GL_FLOAT, GL_FALSE,
                                  static_cast<unsigned int>(at.off));
        glVertexArrayAttribBinding(texto_vao_, at.loc, 1);
        glEnableVertexArrayAttrib(texto_vao_, at.loc);
    }
    glVertexArrayBindingDivisor(texto_vao_, 1, 1);

    std::cout << "[Hud] listo: fuente " << hud::atlas_width() << 'x'
              << hud::atlas_height() << " px\n";
    return true;
}

// guarda los datos de vuelo para el proximo draw()
void Hud::set_state(const HudState& estado) {
    estado_ = estado;
}

// genera la geometria, la sube y la dibuja (dos pasadas de GL)
void Hud::draw(int width, int height) {
    if (width <= 0 || height <= 0) {
        return;                  
    }

    // Geometria (CPU puro). estado + viewport -> lineas y glifos
    std::vector<hud::Line> lineas;
    std::vector<hud::Glyph> glifos;
    hud::build_hud(estado_, width, height, lineas, glifos); //me calcula la geometria del hud usando el estado actual y el tamaño del area d dibujo
//en cpu todavía las cosas
    // Convierto a los formatos que espera la GPU (la instancia) y reservo espacio para todas
    std::vector<InstanciaLinea> inst_lineas;
    inst_lineas.reserve(lineas.size());

    //recorro cada línea y copio sus datos. los 4 valores de posicion quedan juntos en el attr linea
    for (const hud::Line& l : lineas) {
        inst_lineas.push_back({glm::vec4(l.a.x, l.a.y, l.b.x, l.b.y), l.alpha});
    }

    //idem de los formatos, tamb copio los datos
    std::vector<InstanciaGlifo> inst_glifos;
    inst_glifos.reserve(glifos.size());
    for (const hud::Glyph& g : glifos) {
        inst_glifos.push_back({g.pos, g.size, g.uv, g.uv_size, g.color, g.alpha});
    }
//creo una matriz de proyeccion ortografica, para q las coordenadas del hud se interpreten como íxeles. (0,0) en una esquina y(ancho, alto) en otra
//permite justamente eso, pasar de coordenadas del espacio a posiciones en la pantalla (proyección 2d en el render pipeline!)
    const glm::mat4 proj = glm::ortho(0.0f, static_cast<float>(width),
                                      0.0f, static_cast<float>(height));

    //Guardar el estado de GL para restaurarlo al terminar (dos pasadas).
    const bool depth_on = glIsEnabled(GL_DEPTH_TEST);
    const bool cull_on  = glIsEnabled(GL_CULL_FACE);
    const bool blend_on = glIsEnabled(GL_BLEND);
    GLint poly_mode = GL_FILL;
    glGetIntegerv(GL_POLYGON_MODE, &poly_mode); //consulto cómo se estaban dibujando los polígonos y guardo esa config

    // Preparo opengl para el hud
    glDisable(GL_DEPTH_TEST); //el hud se dibuja arriba de la escena así q apago la profundidad
    glDisable(GL_CULL_FACE);//chau descarte de caras
    glEnable(GL_BLEND);//defino como combinar los colores. La opacidad de una línea o glifo usa blend y permite q se vea parcialmente transparente
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);//los triangulos se rellenan

    // líneas
    if (!inst_lineas.empty()) {
        //cargo los datos de las líneas del frame este en el vbo. inst_lineas.data es dónde están los datos en la memoria de la cpu
        glNamedBufferData(lineas_instancias_,
                          static_cast<GLsizeiptr>(inst_lineas.size() * sizeof(InstanciaLinea)),
                          inst_lineas.data(), GL_DYNAMIC_DRAW);
        shader_lineas_.use(); //acivp el shader
        shader_lineas_.set_uniform(loc_lineas_proj_, proj); //le paso al shader la proyeccion ortografica
        shader_lineas_.set_uniform(loc_lineas_color_, hud::color_hud()); //paso el color
        glBindVertexArray(lineas_vao_); //activo el vao de las lineas
        //pido a opengl q dibuje las líneas. GL_lines INDICA Q cada par de vertices forma una línea. gemera 2 vertoces x instancia
        glDrawArraysInstanced(GL_LINES, 0, 2,
                              static_cast<GLsizei>(inst_lineas.size()));
    }

    // textgo
    if (!inst_glifos.empty()) {
        //cargo los datos en el vbo y lo activo
        glNamedBufferData(texto_instancias_,
                          static_cast<GLsizeiptr>(inst_glifos.size() * sizeof(InstanciaGlifo)),
                          inst_glifos.data(), GL_DYNAMIC_DRAW);
        shader_texto_.use();
        shader_texto_.set_uniform(loc_texto_proj_, proj); //paso la proyeccion
        atlas_.bind(0U);                    // conecto el atlas de las letras a la unidad de textura 0
        glBindVertexArray(texto_vao_); //activo el vao
        //pido a opengl q dibuje el texto, los vertices se agrupan de 3 en 3 para formar triangulos, usa 6 vertices q forman 2 triangulos, repite el dibujo x cada caracter
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6,
                              static_cast<GLsizei>(inst_glifos.size()));
    }

    // Restaurar el estado previo de GL
    glBindVertexArray(0);//deactivo el vao q quedo voinculado
    if (depth_on) glEnable(GL_DEPTH_TEST);
    if (cull_on)  glEnable(GL_CULL_FACE);
    if (blend_on) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    glPolygonMode(GL_FRONT_AND_BACK, static_cast<GLenum>(poly_mode));
}


void Hud::clear() {
    if (lineas_vao_ != 0U)        { glDeleteVertexArrays(1, &lineas_vao_);         lineas_vao_ = 0U; }
    if (lineas_instancias_ != 0U) { glDeleteBuffers(1, &lineas_instancias_);        lineas_instancias_ = 0U; }
    if (texto_vao_ != 0U)         { glDeleteVertexArrays(1, &texto_vao_);           texto_vao_ = 0U; }
    if (texto_esquinas_ != 0U)    { glDeleteBuffers(1, &texto_esquinas_);           texto_esquinas_ = 0U; }
    if (texto_instancias_ != 0U)  { glDeleteBuffers(1, &texto_instancias_);         texto_instancias_ = 0U; }

    shader_lineas_.clear();
    shader_texto_.clear();
    atlas_.clear();

    loc_lineas_proj_  = -1;
    loc_lineas_color_ = -1;
    loc_texto_proj_   = -1;
}
