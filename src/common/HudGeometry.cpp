// HudGeometry.cpp — la GEOMETRIA del HUD, CPU puro
// Aca vive todo lo que NO toca la GPU: la fuente bitmap 5x7 (tabla de glifos) y sus metricas,
// el formateo de numeros a texto, build_text y build_hud
#include "Hud.h"

#include <algorithm>   
#include <cmath>      
#include <cstdio>

// Fuente bitmap 5x7. Cada glifo son 7 filas x 5 columnas; '#' = pixel encendido,
// '.' = apagado. La fila 0 es la SUPERIOR. El conjunto cubre lo que usa el HUD:
// espacio, algunos simbolos, digitos y mayusculas.
namespace {

struct Glifo {
    char        caracter;
    const char* filas[7];
};

constexpr int kGlifoW = 5;   // ancho de un glifo (columnas)
constexpr int kGlifoH = 7;   // alto de un glifo (filas)
constexpr int kCeldaW = 6;   // ancho de celda en el atlas: 5 + 1 columna de separacion
constexpr int kAvance  = 6;  // avance monoespaciado (celdas) tras cada caracter

// Color del HUD (rojo)
const glm::vec3 kColorHud(1.0f, 0.22f, 0.16f);

// La tabla define el ORDEN de los glifos dentro del atlas (una fila horizontal).
const Glifo kFuente[] = {
    // - simbolos -
    {' ', {".....",".....",".....",".....",".....",".....","....."}},
    {'-', {".....",".....",".....","#####",".....",".....","....."}},
    {'+', {".....","..#..","..#..","#####","..#..","..#..","....."}},
    {'.', {".....",".....",".....",".....",".....",".##..",".##.."}},
    {'/', {"....#","....#","...#.","..#..",".#...","#....","#...."}},
    {'#', {"#####","#####","#####","#####","#####","#####","#####"}},
    {'0', {".###.","#...#","#...#","#...#","#...#","#...#",".###."}},
    {'1', {"..#..",".##..","..#..","..#..","..#..","..#..",".###."}},
    {'2', {".###.","#...#","....#","...#.","..#..",".#...","#####"}},
    {'3', {".###.","#...#","....#","..##.","....#","#...#",".###."}},
    {'4', {"...#.","..##.",".#.#.","#..#.","#####","...#.","...#."}},
    {'5', {"#####","#....","####.","....#","....#","#...#",".###."}},
    {'6', {"..##.",".#...","#....","####.","#...#","#...#",".###."}},
    {'7', {"#####","....#","...#.","..#..",".#...",".#...",".#..."}},
    {'8', {".###.","#...#","#...#",".###.","#...#","#...#",".###."}},
    {'9', {".###.","#...#","#...#",".####","....#","...#.",".##.."}},
    {'A', {".###.","#...#","#...#","#####","#...#","#...#","#...#"}},
    {'B', {"####.","#...#","#...#","####.","#...#","#...#","####."}},
    {'C', {".###.","#...#","#....","#....","#....","#...#",".###."}},
    {'D', {"####.","#...#","#...#","#...#","#...#","#...#","####."}},
    {'E', {"#####","#....","#....","####.","#....","#....","#####"}},
    {'F', {"#####","#....","#....","####.","#....","#....","#...."}},
    {'G', {".###.","#...#","#....","#.###","#...#","#...#",".####"}},
    {'H', {"#...#","#...#","#...#","#####","#...#","#...#","#...#"}},
    {'I', {".###.","..#..","..#..","..#..","..#..","..#..",".###."}},
    {'J', {"..###","...#.","...#.","...#.","...#.","#..#.",".##.."}},
    {'K', {"#...#","#..#.","#.#..","##...","#.#..","#..#.","#...#"}},
    {'L', {"#....","#....","#....","#....","#....","#....","#####"}},
    {'M', {"#...#","##.##","#.#.#","#.#.#","#...#","#...#","#...#"}},
    {'N', {"#...#","##..#","#.#.#","#..##","#...#","#...#","#...#"}},
    {'O', {".###.","#...#","#...#","#...#","#...#","#...#",".###."}},
    {'P', {"####.","#...#","#...#","####.","#....","#....","#...."}},
    {'Q', {".###.","#...#","#...#","#...#","#.#.#","#..#.",".##.#"}},
    {'R', {"####.","#...#","#...#","####.","#.#..","#..#.","#...#"}},
    {'S', {".###.","#...#","#....",".###.","....#","#...#",".###."}},
    {'T', {"#####","..#..","..#..","..#..","..#..","..#..","..#.."}},
    {'U', {"#...#","#...#","#...#","#...#","#...#","#...#",".###."}},
    {'V', {"#...#","#...#","#...#","#...#","#...#",".#.#.","..#.."}},
    {'W', {"#...#","#...#","#...#","#.#.#","#.#.#","##.##","#...#"}},
    {'X', {"#...#","#...#",".#.#.","..#..",".#.#.","#...#","#...#"}},
    {'Y', {"#...#","#...#",".#.#.","..#..","..#..","..#..","..#.."}},
    {'Z', {"#####","....#","...#.","..#..",".#...","#....","#####"}},
};

constexpr int kCantidad = static_cast<int>(sizeof(kFuente) / sizeof(kFuente[0]));

// posicion del caracter en la tabla, o -1 si no esta en la fuente.
int indice(char c) {
    for (int i = 0; i < kCantidad; ++i) {
        if (kFuente[i].caracter == c) {
            return i;
        }
    }
    return -1;
}

}

namespace hud {

glm::vec3 color_hud() { return kColorHud; }

bool glyph_uv(char c, float& u0, float& v0) {
    const int i = indice(c);
    if (i < 0) {
        return false;                     // caracter fuera de la fuente
    }
    const float ancho = static_cast<float>(atlas_width());
    // El glifo ocupa las columnas [i*kCeldaW, i*kCeldaW+kGlifoW).
    u0 = static_cast<float>(i * kCeldaW) / ancho;
    v0 = 0.0f;
    return true;
}

float glyph_advance(char c) {
    return (indice(c) >= 0) ? static_cast<float>(kAvance) : 0.0f;
}

int atlas_width()  { return kCantidad * kCeldaW; }
int atlas_height() { return kGlifoH; }

// rasteriza los glifos en una imagen RGBA. La fila 0 del buffer es la fila INFERIOR de la textura (v=0 en OpenGL); por
// eso se escribe el glifo de ABAJO hacia ARRIBA (fila de glifo = kGlifoH-1-r).
ImageData build_atlas() {
    const int w = atlas_width();
    const int h = atlas_height();

    ImageData img;
    img.width    = w;
    img.height   = h;
    img.pixels.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4U, 0);

    for (int i = 0; i < kCantidad; ++i) { //recorro cada caracter
        for (int r = 0; r < kGlifoH; ++r) { //para ese caracter, recorro filas de abajo a arriba
            const int fila_glifo = kGlifoH - 1 - r;   // convierto r al orden de filas de kfuente
            const char* fila = kFuente[i].filas[fila_glifo];
            //recorro las columnas de la fila por la que voy, de izquierda a derecha
            for (int c = 0; c < kGlifoW; ++c) {
                if (fila[c] != '#') { //Si no tengo q prender pixel chau
                    continue;
                }
                //calculo la columna del pizel en el atlas (el +c lo ubica al poxel dentro de la celda)
                const int px = i * kCeldaW + c;
                const int py = r; //la fila del pixel en el atlas. Uso r porque las filas se escriben de abajo a arriba
                //en q posicion del arreglo img.pixels arranca este pizel. Cada pixel tiene 4 bytes, uno por canal (rgba)
                const std::size_t idx =
                    (static_cast<std::size_t>(py) * static_cast<std::size_t>(w) +
                     static_cast<std::size_t>(px)) * 4U;
                // Prendo el píxel en blanco y opaco
                img.pixels[idx + 0U] = 255;
                img.pixels[idx + 1U] = 255;
                img.pixels[idx + 2U] = 255;
                img.pixels[idx + 3U] = 255;
            }
        }
    }
    return img;
}

// format_number: numero -> texto con decimales fijos y '.' como separador.
std::string format_number(float valor, int decimales) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer),
                  decimales == 0 ? "%.0f" : "%.1f", static_cast<double>(valor));
    return std::string(buffer);
}

// ancho en pixeles (monoespaciado: todos los caracteres avanzan igual).
float text_width(const std::string& texto, float escala) {
    float ancho = 0.0f;
    for (char c : texto) {
        ancho += glyph_advance(c) * escala;
    }
    return ancho;
}

// texto -> lista de glifos 
void build_text(const std::string& texto, glm::vec2 origen, float escala,
                glm::vec3 color, std::vector<Glyph>& out) {
    float cursor = origen.x; //indica dónde dibujar el prox caracter
    //calcula cuánto ocupa un glifo dentro del atlas usando coordenadas UV entre 0 y 1 -> ej si el glifo es 5x7 pixeles y el atlas 100x10, su tamaño uv es (5/100, 7/10)
    const glm::vec2 uv_size(
        static_cast<float>(kGlifoW) / static_cast<float>(atlas_width()),
        static_cast<float>(kGlifoH) / static_cast<float>(atlas_height()));

    for (char c : texto) {
        float u0, v0;
        if (glyph_uv(c, u0, v0)) { //busca el caracter en el atlas
            Glyph g;
            g.pos     = glm::vec2(cursor, origen.y); //dónde dibujarlo en pantalla
            //alto y ancho del caracter en pantalla multiplicando el tamaño base x escala
            g.size    = glm::vec2(static_cast<float>(kGlifoW) * escala,
                                  static_cast<float>(kGlifoH) * escala);
            g.uv      = glm::vec2(u0, v0); //punto de inicio del recorte de este caracter dentro del atlas
            g.uv_size = uv_size;
            g.color   = color;
            g.alpha   = 1.0f; //opaco
            out.push_back(g);
        }
        cursor += glyph_advance(c) * escala; //avanza el cursor para q el próximo caracter se dibuje
    }
}

// Utilidades de geometri
namespace {

constexpr float kPi = 3.14159265358979323846f;

// rota el punto `p` un angulo `ang` (rad) alrededor del centro `c`.
glm::vec2 rot(glm::vec2 p, glm::vec2 c, float ang) {
    const float cs = std::cos(ang);
    const float sn = std::sin(ang);
    const float dx = p.x - c.x;
    const float dy = p.y - c.y;
    return glm::vec2(c.x + dx * cs - dy * sn, c.y + dx * sn + dy * cs);
}

// 1 en el centro de una cinta y baja a 0 hacia sus bordes (para desvanecer las marcas lejanas)
float fade_borde(float y, float centro, float mitad) {
    const float d = std::abs(y - centro) / std::max(mitad, 1.0f);  // 0..1
    const float suave = 0.75f;                                     // inicio del desvanecido
    if (d < suave) {
        return 1.0f;
    }
    return std::max(0.0f, (1.0f - d) / (1.0f - suave));
}

// agrega un segmento (con sus extremos ya rotados si hace falta).
void linea(glm::vec2 a, glm::vec2 b, float alpha, std::vector<hud::Line>& out) {
    out.push_back({a, b, alpha});
}

} // namespace

void build_hud(const HudState& s, int width, int height, std::vector<Line>& lines, std::vector<Glyph>& glyphs) {
    lines.clear();
    glyphs.clear();

    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    //calculo el centro de a pantalla
    const float cx = w * 0.5f; 
    const float cy = h * 0.5f; 

    // Indicador de ACTITUD (escalera de cabeceo + arco de alabeo, lo q rodea al avion digamos)
    // pixeles por grado!! son 4 pixeles por grado mínimo
    const float ppd = std::max(4.0f, h * 0.009f);
    const float roll = glm::radians(s.roll_deg); //paso el alabeo a radianes

    // Escalera de cabeceo: genero barras horizontales para angulos de -30grados a 30grados, cada 5 grados
    for (int a = -30; a <= 30; a += 5) {
        //desplazamiento verical de cada marca. a == pitch_deg queda en el centro, morro para arriba aumenta el pitch y la escalera va abajo, y viceversa
        const float y = cy + (static_cast<float>(a) - s.pitch_deg) * ppd;
        if (y < -h || y > 2.0f * h) {
            continue;                        // fuera de la ventana: no se dibuja
        }
        float mitad = 26.0f;                 // largo de la barra (cada lado)
        if (a % 10 == 0) mitad = 44.0f;      // lineas "redondas" mas largas
        if (a == 0)      mitad = 60.0f;      // el horizonte, la mas larga
        const float hueco = 24.0f;           // espacio central para el simbolo fijo del avion
//acá formo las líneas izquierda y derecha
        glm::vec2 l0(cx - hueco - mitad, y);
        glm::vec2 l1(cx - hueco, y);
        glm::vec2 r0(cx + hueco, y);
        glm::vec2 r1(cx + hueco + mitad, y);
        const glm::vec2 c(cx, cy);

        //se rotan alrededor del centro con -roll, la escalera gira al contrario del alabeo
        linea(rot(l0, c, -roll), rot(l1, c, -roll), 1.0f, lines);
        linea(rot(r0, c, -roll), rot(r1, c, -roll), 1.0f, lines);
    }

    // Simbolo de referencia FIJO, un circulo central + dos alas.
    const int seg = 20; //divido la circunferencia en 20 tramos rectos
    const float r = 7.0f; //radio en px
    glm::vec2 prev(cx + r, cy); //arranca en el punto de la derecha del circulo pq cx cy es el centro
    for (int i = 1; i <= seg; ++i) { //voy completando la vuelta y uniendo el punto anterior con el nuevo. El 1.0f es la opaciodad
        const float t = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(seg);
        const glm::vec2 p(cx + r * std::cos(t), cy + r * std::sin(t));
        linea(prev, p, 1.0f, lines);
        prev = p;
    }
    //dibuja las 2 alas horizontales. Es una referencia fija
    linea(glm::vec2(cx - 60.0f, cy), glm::vec2(cx - 18.0f, cy), 1.0f, lines);
    linea(glm::vec2(cx + 18.0f, cy), glm::vec2(cx + 60.0f, cy), 1.0f, lines);

    // El radio del arco es el 30% de la dimensión más chiquita de la ventana
    const float radio = std::min(w, h) * 0.30f;
    const int n = 40; //arco en 40 segmentos
    for (int i = 0; i < n; ++i) { //el arco va de -60° a 60°, los convierto a radianes para usar seno y coseno
        const float a0 = glm::radians(-60.0f + 120.0f * static_cast<float>(i) / n);
        const float a1 = glm::radians(-60.0f + 120.0f * static_cast<float>(i + 1) / n);
        glm::vec2 p0(cx + radio * std::sin(a0), cy + radio * std::cos(a0));//calculo los extremos del segmento sobre el arco
        glm::vec2 p1(cx + radio * std::sin(a1), cy + radio * std::cos(a1));
        const glm::vec2 c(cx, cy); //centro de rotación = centro de la pantalla
        linea(rot(p0, c, -roll), rot(p1, c, -roll), 0.85f, lines); //roto ambos extremos alrededor del centro x el ángulo negativo del alabeo y dibujo el segmento c intensidad 0.85
    }
    // Marcas del arco
    const int marcas[] = {-60, -45, -30, -15, 0, 15, 30, 45, 60};
    for (int a : marcas) { //recorro los valores y en cada vuelta dibujo una marca de escala, convirtiendo el valor de grados a rad
        const float ang = glm::radians(static_cast<float>(a));
        const float largo = (a == 0 || std::abs(a) == 60) ? 14.0f : 9.0f;
        glm::vec2 p0(cx + radio * std::sin(ang), cy + radio * std::cos(ang));
        glm::vec2 p1(cx + (radio - largo) * std::sin(ang),
                     cy + (radio - largo) * std::cos(ang));
        const glm::vec2 c(cx, cy);
        linea(rot(p0, c, -roll), rot(p1, c, -roll), 1.0f, lines);
    }
    // Puntero fijo arriba (triangulo que apunta al arco)
    const glm::vec2 tip(cx, cy + radio); //defino la punta
    //dibujo los 3 lados del triángulo
    linea(tip, glm::vec2(cx - 8.0f, cy + radio - 12.0f), 1.0f, lines);
    linea(tip, glm::vec2(cx + 8.0f, cy + radio - 12.0f), 1.0f, lines);
    linea(glm::vec2(cx - 8.0f, cy + radio - 12.0f),
          glm::vec2(cx + 8.0f, cy + radio - 12.0f), 1.0f, lines);

    // cinta d velocidad
    const float tape_x = w * 0.08f; //8% de ancho desde el lado izq
    //límites verticales
    const float top    = h * 0.82f;
    const float bottom = h * 0.18f;
    const float px_vel = (top - bottom) / 150.0f;    // 150 m/s visibles
    const float v      = s.speed_ms;
    const int paso     = 5;                          // marcas menores cada 5 m/s
    const int mayor    = 25;                         // marcas mayores cada 25 m/s

    for (int t = -150; t <= 150; t += paso) { //recorre posiciones de velocidad relativas al valor actual (q va en el centro), desde 150m/s hasta 150m/s por arriba, en saltos de 5
        const float val = std::round(v / paso) * paso + static_cast<float>(t); //redondeo la velocidad al múltiplo de 5 más cercano y sumo el desplazamiento t para q salte suave
        const float y = cy + (val - v) * px_vel; //convierte la velocidad en una coordenada vertical. A + velocidad + arriba
        if (y < bottom || y > top) {
            continue;
        }
        const bool esMayor = (static_cast<int>(std::lround(val)) % mayor) == 0; //si es múltiplo de 25, es marca grande
        const float largo = esMayor ? 26.0f : 14.0f;
        //dibujo lnuea desde el borde hasta la derecha. La intensidad se calcula con fade_borde dependiendo de q tan cerca esté del centro
        linea(glm::vec2(tape_x, y), glm::vec2(tape_x + largo, y),
              fade_borde(y, cy, (top - bottom) * 0.5f), lines);
    }
    // Puntero fijo (triangulo) hacia la cinta.
    linea(glm::vec2(tape_x, cy), glm::vec2(tape_x + 16.0f, cy + 8.0f), 1.0f, lines);
    linea(glm::vec2(tape_x, cy), glm::vec2(tape_x + 16.0f, cy - 8.0f), 1.0f, lines);
    linea(glm::vec2(tape_x + 16.0f, cy + 8.0f), glm::vec2(tape_x + 16.0f, cy - 8.0f), 1.0f, lines);

    // Lectura numerica de velocidad (a la derecha de la cinta).
    build_text(format_number(v, 0), glm::vec2(tape_x + 24.0f, cy - 10.0f),
               3.0f, kColorHud, glyphs);
    build_text("M/S", glm::vec2(tape_x + 24.0f, cy - 34.0f), 2.0f, kColorHud, glyphs);

    // Cinta de altitud
    const float alt_x = w * 0.92f; //al 92% de ancho, cerca del borde derecho
    const float px_alt = (top - bottom) / 800.0f;    // 800 m visibles
    const float alt    = s.altitude_m; //copio la altitud
    const int paso_alt  = 20;                        // marca menor cada 20 m
    const int mayor_alt = 100;                       // marca mayor cada 100 m

    for (int t = -400; t <= 400; t += paso_alt) { // +-400m en función de la altura actual en pasos de 20
        const float val = std::round(alt / paso_alt) * paso_alt + static_cast<float>(t);
        const float y = cy + (val - alt) * px_alt; //convierto diferencia de altitud a posicion vertical
        if (y < bottom || y > top) {
            continue;
        }
        const bool esMayor = (static_cast<int>(std::lround(val)) % mayor_alt) == 0;
        const float largo = esMayor ? 26.0f : 14.0f;
        linea(glm::vec2(alt_x, y), glm::vec2(alt_x - largo, y),
              fade_borde(y, cy, (top - bottom) * 0.5f), lines);
    }
    // Puntero fijo (triangulo) hacia la cinta
    linea(glm::vec2(alt_x, cy), glm::vec2(alt_x - 16.0f, cy + 8.0f), 1.0f, lines);
    linea(glm::vec2(alt_x, cy), glm::vec2(alt_x - 16.0f, cy - 8.0f), 1.0f, lines);
    linea(glm::vec2(alt_x - 16.0f, cy + 8.0f), glm::vec2(alt_x - 16.0f, cy - 8.0f), 1.0f, lines);

    // Lectura numerica de altitud
    const std::string texto_alt = format_number(alt, 0);
    const float ancho_alt = text_width(texto_alt, 3.0f);
    build_text(texto_alt, glm::vec2(alt_x - 24.0f - ancho_alt, cy - 10.0f),
               3.0f, kColorHud, glyphs);
    build_text("ALT", glm::vec2(alt_x - 24.0f - text_width("ALT", 2.0f), cy - 34.0f),
               2.0f, kColorHud, glyphs);

    //VELOCIDAD VERTICAL, INDICA SI EL AVIÓN SUBE O BAJA (NEGATIVO) Y A Q VELOCIDAD ASÍ Q LO METO TMB
    const std::string texto_vs =
        (s.vspeed_ms >= 0.0f ? "+" : "") + format_number(s.vspeed_ms, 1);
    build_text("VS " + texto_vs,
               glm::vec2(alt_x - 24.0f - text_width("VS " + texto_vs, 2.0f),
                         cy - 54.0f),
               2.0f, kColorHud, glyphs);

    // RUMBO (texto centrado arriba)
    //preparo el rumbo. 0° es q apunta al norte. HDG es heading, y lo expreso en grados. Lo formateo sin decimales y aplico módulo 360 para gestionar negativos
    const std::string texto_hdg = "HDG " + format_number(
        std::fmod(s.heading_deg + 360.0f, 360.0f), 0);
    const float ancho_hdg = text_width(texto_hdg, 2.0f); //ancho del texto para centrarlo
    //dibuja el rumbo centrado horixontalmente
    build_text(texto_hdg, glm::vec2(cx - ancho_hdg * 0.5f, h - 34.0f), 2.0f, kColorHud, glyphs);

    // Progreso de navegacion
    const std::string texto_circuito =
        s.checkpoints_total > 0 &&
                s.checkpoints_passed >= s.checkpoints_total
            ? "CIRCUITO COMPLETO"
            : "CHECKPOINT " + std::to_string(s.checkpoints_passed) + "/" +
                  std::to_string(s.checkpoints_total);
    const float ancho_circuito = text_width(texto_circuito, 2.0f);
    build_text(texto_circuito,
               glm::vec2(cx - ancho_circuito * 0.5f, h - 54.0f),
               2.0f, kColorHud, glyphs);

    // Recordatorio fijo de los mandos, en la misma fuente que el resto del HUD
    const float help_x       = 14.0f;
    const float help_escala  = 2.0f;
    const float help_espacio = 20.0f;   // separacion vertical entre lineas
    const char* ayudas[] = {
        "W/S CABECEO   A/D ALABEO",
        "FLECHAS TIMON Y POTENCIA",
        "ESPACIO PAUSA   C VISTA",
        "F ALAMBRE   ESC SALIR",
    };
    float help_y = h - 28.0f;
    for (const char* texto : ayudas) {
        build_text(texto, glm::vec2(help_x, help_y), help_escala, kColorHud, glyphs);
        help_y -= help_espacio;
    }

    // Minimapaaa
    if (!s.puertas_minimapa.empty()) {
        const float lado = std::min(w, h) * 0.26f; //tamaño del mapa es cuadrado con un lado del tamaño del 26% de la dimensión menor d la ventana
        //esquina inferior izq del mapa
        const float mx = w * 0.16f;
        const float my = 14.0f;
//inicializo los límites del mundo usando la posición del avión cosa de q quede incluído en el área dentro del minimapa
        float min_x = s.avion_x, max_x = s.avion_x;
        float min_z = s.avion_z, max_z = s.avion_z;
        for (const auto& p : s.puertas_minimapa) { //recorre las puertas para ampliar los límites y entren todas
            min_x = std::min(min_x, p.x);
            max_x = std::max(max_x, p.x);
            min_z = std::min(min_z, p.z);
            max_z = std::max(max_z, p.z);
        }
        //alto y ancho del área en coordenadas del mundo
        const float ancho_mundo = std::max(max_x - min_x, 1.0f);
        const float alto_mundo = std::max(max_z - min_z, 1.0f);
        //margen del 18% a c lado para q las puertas y el avión no queden pegados al borde del mapa
        min_x -= ancho_mundo * 0.18f;
        max_x += ancho_mundo * 0.18f;
        min_z -= alto_mundo * 0.18f;
        max_z += alto_mundo * 0.18f;
//calcula píxeles x unidad de mundo. usa la dimensión mayor del área para q todo entre en el cuadrado sin deformar la escala XZ
        const float escala = lado / std::max(max_x - min_x, max_z - min_z);
        //defino función local q convierte coordenadas del mundo (x,z) en coordenadas minimapa! y no me importa porque la altura no mueve el minimapa
        auto a_mapa = [&](float x, float z) {//convierte x desplazandola desde min_x. Para z resta desde max_z porq en pantalla la coordenada vertical crece para arriba
            return glm::vec2(mx + (x - min_x) * escala,
                             my + (max_z - z) * escala);
        };

        build_text("RUTA", glm::vec2(mx, my + lado + 8.0f),
                   2.0f, kColorHud, glyphs);
        linea(glm::vec2(mx, my), glm::vec2(mx + lado, my), 0.9f, lines);
        linea(glm::vec2(mx + lado, my), glm::vec2(mx + lado, my + lado), 0.9f, lines);
        linea(glm::vec2(mx + lado, my + lado), glm::vec2(mx, my + lado), 0.9f, lines);
        linea(glm::vec2(mx, my + lado), glm::vec2(mx, my), 0.9f, lines);
//defino q cada marcador de puerta vamida 16x 16 pixeles, 8 de cada lado de su centro
        const float medio = 8.0f;
        float u0 = 0.0f, v0 = 0.0f;
        glyph_uv('#', u0, v0); //busco en el atlas de la fuente las coordenadas de textura del caracter # y las guardo en u0, v0
        //calculo q fracción del atlas ocupa una celda de glifo en ancho y alto, lo uso para muestrear solo el #
        const glm::vec2 uv_size(
            static_cast<float>(kGlifoW) / static_cast<float>(atlas_width()),
            static_cast<float>(kGlifoH) / static_cast<float>(atlas_height()));
            //vector para guardar las posiciones de las puertas ya convertidas al mapa. Reservo espacio para todas
        std::vector<glm::vec2> puntos_ruta;
        puntos_ruta.reserve(s.puertas_minimapa.size());
        for (const auto& p : s.puertas_minimapa) { //recorro cada puerta
            //convierto la posición de c/u a coordenadas del minimapa y la guardo
            const glm::vec2 c = a_mapa(p.x, p.z);
            puntos_ruta.push_back(c);
            //defino todas las cositas de la puerta
            Glyph g;
            g.pos = glm::vec2(c.x - medio, c.y - medio);
            g.size = glm::vec2(medio * 2.0f, medio * 2.0f);
            g.uv = glm::vec2(u0, v0);
            g.uv_size = uv_size;
            g.color = p.color;
            g.alpha = 1.0f;
            glyphs.push_back(g);
        }
        for (std::size_t i = 0; i < puntos_ruta.size(); ++i) { //recorre las posiciones de las puertas para dibujar coneciones entre ellas
            const std::size_t siguiente = (i + 1) % puntos_ruta.size(); //calcula el índice de la próxima puerta. Desp de la última vuelve a la primera
            linea(puntos_ruta[i], puntos_ruta[siguiente], 0.75f, lines); //dibujo la conexión
        }

        const glm::vec2 av = a_mapa(s.avion_x, s.avion_z);
        glm::vec2 dir(s.avion_fx, -s.avion_fz); //vector dirección del avión en los ejes del mapa. Niego fz pq el eje vertical del mapa está invertido respecto al mundo
        const float largo_dir = glm::length(dir);
       //normalizo si hace falta
        if (largo_dir > 1.0e-4f) {
            dir /= largo_dir;
        } else {
            dir = glm::vec2(0.0f, 1.0f);
        }
        //calculo los vértices y dibujo el triánfulo
        const float punta = 11.0f;
        const float base = 6.0f;
        const glm::vec2 tip(av.x + dir.x * punta, av.y + dir.y * punta);
        const glm::vec2 perp(-dir.y, dir.x);
        const glm::vec2 izq(av.x - dir.x * base + perp.x * base,
                            av.y - dir.y * base + perp.y * base);
        const glm::vec2 der(av.x - dir.x * base - perp.x * base,
                            av.y - dir.y * base - perp.y * base);
        linea(tip, izq, 1.0f, lines);
        linea(tip, der, 1.0f, lines);
        linea(izq, der, 1.0f, lines);
    }
}

} 
