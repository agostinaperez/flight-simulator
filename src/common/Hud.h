#pragma once

#include <glm/glm.hpp>                
#include <string>                     
#include <vector>                     

#include "ResourceManager.h"          
#include "Shader.h"                   
#include "Texture.h"                  

// los datos de vuelo que muestra el HUD
// Lo arma el main a partir del estado del FDM (dlfdm::AircraftState). No sabe nada de GPU
struct HudState {
    float pitch_deg   = 0.0f;   // cabeceo (positivo = nariz arriba)
    float roll_deg    = 0.0f;   // alabeo (positivo = ala derecha abajo)
    float heading_deg = 0.0f;   // rumbo (0..360)
    float altitude_m  = 0.0f;   // altitud en metros
    float speed_ms    = 0.0f;   // velocidad (TAS) en m/s
    float vspeed_ms   = 0.0f;   // velocidad vertical en m/s (positivo = sube)
    int checkpoints_passed = 0; // checkpoints de navegacion completados
    int checkpoints_total = 0;  // cantidad total del circuito

    // Minimapa: posiciones y colores de los checkpoints, y pose horizontal del avion.
    struct PuertaMinimapa {
        float x;
        float z;
        glm::vec3 color;
    };
    std::vector<PuertaMinimapa> puertas_minimapa;
    float avion_x = 0.0f;
    float avion_z = 0.0f;
    float avion_fx = 0.0f;
    float avion_fz = 0.0f;
};

namespace hud {

// un segmento del HUD, en pixeles
struct Line {
    glm::vec2 a;                   // extremo inicial (px)
    glm::vec2 b;                   // extremo final (px)
    float     alpha = 1.0f;        // opacidad (1 = opaco, 0 = desvanecido)
};

//un glifo (dibujito d un caracter) de texto para el dibujo instanciado de texto.
struct Glyph {
    glm::vec2 pos;                 // esquina inferior-izquierda (px)
    glm::vec2 size;                // tamano en pixeles
    glm::vec2 uv;                  // UV inferior-izquierda dentro del atlas
    glm::vec2 uv_size;             // tamano del glifo en UV
    glm::vec3 color;               // color del texto (RGB)
    float     alpha = 1.0f;        // opacidad
};

// Fuente bitmap 5x7: cada caracter usa una grilla de 5 columnas por 7 filas.
// En la tabla de HudGeometry, # es un pixel prendido y . significa vacio.
//   glyph_advance(c) : cuantas CELDAS avanza el cursor tras el caracter (fijo 6).
//   atlas_width/height : tamano del atlas en pixeles (lo usa Hud para la textura).

// Busca el caracter en el atlas y llena con las coordenadas de su rectangulo
bool glyph_uv(char c, float& u0, float& v0);
float glyph_advance(char c);
int atlas_width();
int atlas_height();

// junta los dibujitos d todos los caracteres soportados en una sola imágen, uno al lado del otro, y cargo esa imagen como textura
//para q la gpu la pueda consultar al dibujar el texto. Los px de la letra son opacos, los del fondo transparentes
ImageData build_atlas();

glm::vec3 color_hud();

std::string format_number(float valor, int decimales);

//ancho en pixeles de un texto a una escala dada
float text_width(const std::string& texto, float escala);

//convierte un texto en una lista de glifos, con su color y escala.
//   origen : esquina inferior-izquierda del texto (px).
//   escala : factor de tamano (1 = glifo de 5x7 px, 2 = 10x14, ...).
void build_text(const std::string& texto, glm::vec2 origen, float escala,
                glm::vec3 color, std::vector<Glyph>& out);

// build_hud: genera TODA la geometria del HUD para un estado y un viewport.
//   estado          : datos de vuelo.
//   width, height   : tamano del framebuffer en pixeles.
//   lines, glyphs   : salidas (se limpian al entrar).
// Es CPU puro: no toca OpenGL, por eso se puede probar en los tests.
void build_hud(const HudState& estado, int width, int height,
               std::vector<Line>& lines, std::vector<Glyph>& glyphs);

} // namespace hud

// Hud — la duena de los recursos de GPU del HUD (shaders, atlas, buffers).
class Hud {
public:
    Hud() = default;
    ~Hud();

    // Sin copias: dos dueños de los mismos nombres de GPU = doble borrado.
    Hud(const Hud&) = delete;
    Hud& operator=(const Hud&) = delete;

    // compila los shaders, arma el atlas de la fuente y crea los VAO/VBO.
    //   fuente_lineas : ShaderSource del programa de lineas (hud_lines).
    //   fuente_texto  : ShaderSource del programa de texto (hud_text).
    bool init(const ShaderSource& fuente_lineas, const ShaderSource& fuente_texto);

    //guarda los datos de vuelo; se consumen en el proximo draw()
    void set_state(const HudState& estado);

    // draw: dibuja el HUD completo con el viewport actual (en pixeles)
    void draw(int width, int height);

private:
    void clear();

    Shader shader_lineas_;          // programa de lineas instanciadas
    Shader shader_texto_;           // programa de texto instanciado
    Texture atlas_;                 // atlas de la fuente 5x7

    // Objetos del dibujo de LINEAS (un VAO + VBO de instancias).
    unsigned int lineas_vao_       = 0U;
    unsigned int lineas_instancias_ = 0U;

    unsigned int texto_vao_        = 0U;
    unsigned int texto_esquinas_   = 0U;
    unsigned int texto_instancias_ = 0U;

    // Ubicaciones de uniforms (se consultan una vez en init).
    int loc_lineas_proj_  = -1;
    int loc_lineas_color_ = -1;
    int loc_texto_proj_   = -1;

    HudState estado_{};             // ultimos datos de vuelo recibidos
};
