#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <exception>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <dlfdm/fdmsolver.h>
#include <dlfdm/models/aircraft/jettrainer.h>

#include "common/Aircraft.h"
#include "common/CameraCommand.h"
#include "common/CameraSystem.h"
#include "common/Circuit.h"
#include "common/FlightData.h"
#include "common/GroundContact.h"
#include "common/Hud.h"
#include "common/InputHandler.h"
#include "common/Material.h"
#include "common/Primitives.h"
#include "common/RenderItem.h"
#include "common/ResourceManager.h"
#include "common/Shader.h"
#include "common/Terrain.h"
#include "common/Texture.h"

namespace {

// Ancho inicial de la ventana, en pixeles. No limita los redimensionamientos.
constexpr int kAncho = 1280;
// Alto inicial de la ventana, en pixeles.
constexpr int kAlto = 720;
// Duracion de cada paso del modelo de vuelo: 1/120 s equivale a 120 Hz.
constexpr double kPasoFijo = 1.0 / 120.0;
// Maximo tiempo real que se acepta de un solo cuadro para recuperar atrasos.
// Evita ejecutar cientos de pasos si el programa se frena o pierde foco.
constexpr double kMaxTiempoPorCuadro = 0.25;
// Tiempo entre actualizaciones del titulo con altitud, velocidad y otros datos.
constexpr double kIntervaloTelemetria = 0.25;
// Factor que convierte el tamano normalizado del modelo visual a metros.
// Solo escala la representacion dibujada; no cambia el tamano del avion del FDM.
//PASO DE LA ESCALA NORMALIZADA DEL MUNDO A UNA ESCALA ADECUADA PARA LA ESCENA. o sea ocupa 8 unidades del mundo (Metros)
constexpr float kEscalaAvionMetros = 8.0f;
// La base del terreno se pone a esta distancia abajo de la altura inicial.
// Es una referencia visual fija, no una elevacion geografica real.
constexpr float kAlturaTerrenoBajoAvion = 80.0f;
// Separacion adicional para q el avion no atraviese el suelo.
constexpr float kMargenContactoTerreno = 0.25f;

// Estado que comparten los callbacks de GLFW y el bucle principal.
struct Aplicacion {
    // La camara necesita las dimensiones iniciales para armar su proyeccion.
    Aplicacion() : camara(kAncho, kAlto) {}

    InputHandler entradas;      // Lee teclas y produce mandos para el FDM.
    CameraSystem camara;        // Calcula las matrices de la vista activa.
    bool wireframe = false;     // Si es true, se dibujan aristas en vez de relleno.
    bool cursor_inicializado = false; // Evita un salto al tomar la primera posicion.
    double mouse_x = 0.0;       // Ultima coordenada X para calcular el delta del mouse.
    double mouse_y = 0.0;       // Ultima coordenada Y para calcular el delta del mouse.
};

// Parametros de iluminacion que se envian a los shaders de la escena.
struct Iluminacion {
    glm::vec3 direccion_sol;    // Direccion desde la que llega la luz direccional.
    glm::vec3 color_sol;        // Color/intensidad de la luz directa (RGB).
    glm::vec3 ambiente;         // Luz de base que ilumina aun las zonas en sombra.
    glm::vec3 color_niebla;     // Color con el que se mezclan objetos lejanos.
    float visibilidad;          // Distancia caracteristica a la que actua la niebla.
    bool correccion_gamma;      // Indica al shader si debe corregir gamma.
};

// Ubicaciones de uniforms consultadas una vez despues de compilar cada shader.
struct UbicacionesIluminacion {
    int direccion_sol;      // Uniform uSolDir.
    int color_sol;          // Uniform uSolColor.
    int ambiente;           // Uniform uAmbiente.
    int ojo;                // Uniform uOjo: posicion de la camara en el mundo.
    int color_niebla;       // Uniform uNieblaColor.
    int visibilidad;        // Uniform uVisibilidad.
    int correccion_gamma;   // Uniform uCorreccion.
};

void informar_error_glfw(int codigo, const char* descripcion) {
    // GLFW deriva los errores a esta funcion para que aparezcan en la consola.
    std::cerr << "[GLFW] Error " << codigo << ": " << descripcion << '\n';
}

// GLFW llama esto al cambiar el framebuffer; se actualizan tanto OpenGL como
// la proyeccion de la camara para conservar la relacion de aspecto.
void ajustar_viewport(GLFWwindow* ventana, int ancho, int alto) {
    // Ajusta el rectangulo donde OpenGL dibuja al nuevo tamano del framebuffer.
    glViewport(0, 0, ancho, alto);
    // Recupera el estado de la aplicacion asociado a esta ventana.
    auto* aplicacion = static_cast<Aplicacion*>(
        glfwGetWindowUserPointer(ventana));
    // La camara tambien necesita el nuevo tamano para actualizar la perspectiva.
    if (aplicacion != nullptr) {
        aplicacion->camara.set_viewport(ancho, alto);
    }
}

// llamo a esto cada vez q presiono una tecla. Acá se manejan los eventos relacionados con la ventana, y el resto de cosas
//se delegan al InputHandler, que traduce las teclas a mandos de vuelo y pausa. El InputHandler no sabe nada de GLFW ni de la ventana.
void procesar_tecla(GLFWwindow* ventana, int tecla, int, int accion, int) {
    // El puntero lo registro al iniciar la escena como para obtener el estado de la app
    auto* aplicacion = static_cast<Aplicacion*>(glfwGetWindowUserPointer(ventana));
    if (aplicacion == nullptr) {
        return;
    }

    // Escape cierra la ventana unicamente al presionar (no al mantener/repetir).
    if (tecla == GLFW_KEY_ESCAPE && accion == GLFW_PRESS) {
        glfwSetWindowShouldClose(ventana, GLFW_TRUE);
    }
    // F alterna entre poligonos rellenos y contornos (wireframe).
    if (tecla == GLFW_KEY_F && accion == GLFW_PRESS) {
        aplicacion->wireframe = !aplicacion->wireframe;
    }
    // C pasa a la siguiente vista: orbital, persecucion o cabina.
    if (tecla == GLFW_KEY_C && accion == GLFW_PRESS) {
        aplicacion->camara.cycle_mode();
    }
    // El manejador independiente traduce las demas teclas a mandos y pausa.
    aplicacion->entradas.on_key(tecla, accion);
}

// Convierte el movimiento del mouse en deltas de camara. El modo orbital es el
// unico que los consume; las vistas de cabina y persecucion siguen al avion.
CameraCommand leer_comando_camara(GLFWwindow* ventana,
                                  Aplicacion& aplicacion) {
    double x = 0.0;
    double y = 0.0;
    // GLFW entrega la posicion actual del cursor en coordenadas de ventana.
    glfwGetCursorPos(ventana, &x, &y);

    if (!aplicacion.cursor_inicializado) {
        // La primera lectura solo establece referencia; no debe mover la camara.
        aplicacion.mouse_x = x;
        aplicacion.mouse_y = y;
        aplicacion.cursor_inicializado = true;
        return {};
    }

    // Diferencia entre esta lectura y la anterior: cuanto se movio el cursor.
    const double dx = x - aplicacion.mouse_x;
    const double dy = y - aplicacion.mouse_y;
    // Guardar la lectura actual para que sea la referencia del proximo cuadro.
    aplicacion.mouse_x = x;
    aplicacion.mouse_y = y;

    CameraCommand comando;
    // Con boton izquierdo, el movimiento horizontal/vertical rota la orbital.
    if (glfwGetMouseButton(ventana, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS) {
        comando.yaw_delta = static_cast<float>(-dx) * 0.005f;
        comando.pitch_delta = static_cast<float>(-dy) * 0.005f;
    }
    // Con boton derecho, el movimiento vertical acerca o aleja la orbital.
    if (glfwGetMouseButton(ventana, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS) {
        comando.dist_delta = static_cast<float>(dy) * 0.05f;
    }
    return comando;
}

// Estima cuanto sobresale el avion por abajo del centro de gravedad segun su
// orientacion, para que alas y empenajes no atraviesen el terreno.
float despeje_avion(const glm::mat4& orientacion) {
    // Caja envolvente del modelo procedural medida desde el centro de gravedad.
    // Proyectar sus semiejes al vertical evita que alas o empenajes atraviesen
    // el relieve cuando el avión está inclinado.
    // Contribucion vertical de cada semieje local del modelo (x, y y z).
    const float radio_vertical =
        std::abs(orientacion[0].y) * 1.10f +
        std::abs(orientacion[1].y) * 0.22f +
        std::abs(orientacion[2].y) * 0.65f;
    // Se escala la caja a metros y se agrega un pequeno margen anti-penetracion.
    return kEscalaAvionMetros * radio_vertical + kMargenContactoTerreno;
}

// Se buscan una vez los nombres de uniforms que se usan en todos los cuadros.
UbicacionesIluminacion buscar_ubicaciones_iluminacion(const Shader& shader) {
    // shader.loc obtiene la ubicacion de cada variable uniforme por su nombre.
    return {
        shader.loc("uSolDir"),
        shader.loc("uSolColor"),
        shader.loc("uAmbiente"),
        shader.loc("uOjo"),
        shader.loc("uNieblaColor"),
        shader.loc("uVisibilidad"),
        shader.loc("uCorreccion"),
    };
}

void enviar_iluminacion(const Shader& shader,
                        const UbicacionesIluminacion& ubicaciones,
                        const Iluminacion& iluminacion,
                        const glm::vec3& ojo) {
    // Los valores comunes de luz se comparten entre terreno, avion y fondo.
    // set_uniform actualiza el valor en el programa de shader activo.
    shader.set_uniform(ubicaciones.direccion_sol, iluminacion.direccion_sol);
    shader.set_uniform(ubicaciones.color_sol, iluminacion.color_sol);
    shader.set_uniform(ubicaciones.ambiente, iluminacion.ambiente);
    shader.set_uniform(ubicaciones.ojo, ojo);
    shader.set_uniform(ubicaciones.color_niebla, iluminacion.color_niebla);
    shader.set_uniform(ubicaciones.visibilidad, iluminacion.visibilidad);
    shader.set_uniform(ubicaciones.correccion_gamma,
                       iluminacion.correccion_gamma);
}

glm::vec3 calcular_color_horizonte(
    const std::array<const ImageData*, 6>& caras) {
    // El promedio del centro de las caras laterales da un color de niebla que
    // combina visualmente con el horizonte del cubemap.
    constexpr std::array<int, 4> kCarasLaterales{0, 1, 4, 5};
    // Acumuladores double reducen el error al promediar muchos pixeles.
    double rojo = 0.0;
    double verde = 0.0;
    double azul = 0.0;
    std::size_t cantidad = 0;

    // Recorre solo las caras horizontales; arriba y abajo no representan horizonte.
    for (const int indice : kCarasLaterales) {
        const ImageData& cara = *caras[static_cast<std::size_t>(indice)];
        // Se toma una fila central y se promedian todos sus pixeles.
        const int fila = cara.height / 2;
        for (int columna = 0; columna < cara.width; ++columna) {
            // Cada pixel tiene cuatro bytes RGBA; se acumulan solo RGB.
            const std::size_t pixel =
                static_cast<std::size_t>(fila * cara.width + columna) * 4U;
            rojo += cara.pixels[pixel];
            verde += cara.pixels[pixel + 1U];
            azul += cara.pixels[pixel + 2U];
            ++cantidad;
        }
    }

    if (cantidad == 0U) {
        throw std::runtime_error("No se pudo calcular el color del horizonte.");
    }

    // Normaliza los bytes de 0..255 al rango 0..1, luego pasa de sRGB a lineal.
    const glm::vec3 srgb(
        static_cast<float>(rojo / static_cast<double>(cantidad)) / 255.0f,
        static_cast<float>(verde / static_cast<double>(cantidad)) / 255.0f,
        static_cast<float>(azul / static_cast<double>(cantidad)) / 255.0f);
    return glm::pow(srgb, glm::vec3(2.2f));
}

// Construye un circuito de navegación a la misma altura q el avión
std::vector<circuito::Gate> construir_circuito(const glm::vec3& inicio) {
    constexpr float kAncho = 160.0f;  // ancho de la abertura.
    constexpr float kAlto = 80.0f;    // alto de la abertura.

    // El avión arranca mirando hacia -Z (adelante/norte. me confunde un poco). Los primeros checkpoints quedan ahí alineadas porque la verdad que no sé jugar a videojuegos 
    //y no logro embocar el avión adentro del aro así q necesito algo fácil en esta vida
    const std::vector<glm::vec3> desplazamientos{
        {0.0f, 0.0f, -350.0f},
        {0.0f, 0.0f, -850.0f},
        {450.0f, 0.0f, -1150.0f},
        {900.0f, 0.0f, -650.0f},
        {600.0f, 0.0f, 0.0f},
    };
    std::vector<glm::vec3> posicion; //lsita vacía de las posiciones de las puertas
    posicion.reserve(desplazamientos.size()); //reservo espacio en la memoria para la cantidad de puertas
    for (const glm::vec3& desplazamiento : desplazamientos) {
        posicion.push_back(inicio + desplazamiento); //suma componente a componente la posicion inicial con el desplazamiento de cada puerta y lo agrega a la lista de posiciones
    }

    // Cada puerta mira a la siguiente; la ultima mira a la primera 
    std::vector<circuito::Gate> puertas;
    for (std::size_t i = 0; i < posicion.size(); ++i) {
        const std::size_t siguiente = (i + 1) % posicion.size();
        circuito::Gate puerta;
        puerta.pos = posicion[i];
        puerta.normal = glm::normalize(
            posicion[siguiente] - posicion[i]);
        puerta.width = kAncho;
        puerta.height = kAlto;
        puertas.push_back(puerta);
    }
    return puertas;
}

// Dibuja una lista de RenderItem con el shader iluminado: por cada pieza fija su matriz de modelo, su matriz normal y su material, y dibuja su malla indexada.
void dibujar_items(const Shader& shader, const std::vector<RenderItem>& items,
                   int modelo, int matriz_normal, int kd, int ka, int ks, int ns) {
    for (const RenderItem& pieza : items) {
        shader.set_uniform(modelo, pieza.model);
        //calculo la matriz normal pq algunas piezas se escalan distintas en cada eje. Hago la inversa transpuesta de
        //la matriz 3x3 de la parte superior izquierda de la matriz 4x4 de modelo. La matriz normal transforma normales del espacio local al espacio mundo.
        const glm::mat3 normal = glm::transpose(glm::inverse(glm::mat3(pieza.model)));
        shader.set_uniform(matriz_normal, normal);
        shader.set_uniform(kd, pieza.material.kd);
        shader.set_uniform(ka, pieza.material.ka);
        shader.set_uniform(ks, pieza.material.ks);
        shader.set_uniform(ns, pieza.material.ns);
        glBindVertexArray(pieza.mesh->vao()); //activo el vao de esa pieza
        glDrawElements(GL_TRIANGLES, pieza.mesh->count(), GL_UNSIGNED_INT, nullptr);
    }
}

void actualizar_telemetria(GLFWwindow* ventana, const dlfdm::AircraftState& estado, const dlfdm::ControlInputs& controles,
    bool pausado, bool contacto_terreno, const char* vista, std::size_t puertas_pasadas, std::size_t puertas_total) {
    // La telemetria se muestra en el titulo de la ventana, no dentro de la escena. La conversion de posicion/actitud esta centralizada en FlightData.
    const float altitud = -estado.inertial_position.z; // NED: Z positivo apunta abajo.
    const float velocidad = glm::length(estado.body_velocity); // Modulo de la velocidad.
    std::ostringstream titulo;
    // Los angulos internos estan en radianes; degrees los convierte para mostrar.
    titulo << "Flight Simulator | ALT " << static_cast<int>(altitud)
           << " m | TAS " << static_cast<int>(velocidad)
           << " m/s | pitch " << static_cast<int>(glm::degrees(estado.theta))
           << " deg | roll " << static_cast<int>(glm::degrees(estado.phi))
           << " deg | throttle "
           << static_cast<int>(controles.throttle * 100.0f) << "%"
           << " | circuito " << puertas_pasadas << '/' << puertas_total
           << " | vista " << vista;
    if (pausado) {
        titulo << " | PAUSADO";
    }
    if (contacto_terreno) {
        titulo << " | CONTACTO CON TERRENO";
    }
    glfwSetWindowTitle(ventana, titulo.str().c_str());
}

} // namespace

int main() {
    // GLFW y OpenGL se inicializan antes de crear los recursos de la escena.
    glfwSetErrorCallback(informar_error_glfw);
    if (glfwInit() != GLFW_TRUE) {
        // Sin GLFW no hay ventana ni contexto donde dibujar.
        std::cerr << "No se pudo inicializar GLFW.\n";
        return 1;
    }

    // Se solicita OpenGL 4.6 y el perfil core
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    // Crea la ventana inicial usando el ancho y alto definidos arriba.
    GLFWwindow* ventana = glfwCreateWindow(kAncho, kAlto, "Simulador de vuelo 2026, Agostina Perez", nullptr, nullptr);
    if (ventana == nullptr) {
        // Si falla la ventana, liberar GLFW antes de terminar.
        std::cerr << "No se pudo crear la ventana OpenGL.\n";
        glfwTerminate();
        return 1;
    }

    // seteo el contexto de opengl de la ventana q recién creé. No voy a generar otras ventanas en principio, onda no voy a necesitar "cambiar de contexto"
    //pero igual necesito activar este
    glfwMakeContextCurrent(ventana);

    //el getprocaddress es para que glad pueda cargar las funciones de opengl q estan en la tarjeta de video, si devuelve 0 es que no pudo cargarlas
    if (gladLoadGL(glfwGetProcAddress) == 0) {
        // GLAD carga las direcciones de las funciones OpenGL disponibles.
        std::cerr << "No se pudieron cargar las funciones de OpenGL con GLAD.\n";
        glfwDestroyWindow(ventana);
        glfwTerminate();
        return 1;
    }

    // El codigo de salida pasa a 1 si hay un error
    int resultado = 0;
    try {
        {
            //Llamo a la clase aplicacion para que guarde el estado de la escena y lo pueda usar los callbacks de glfw (ajustar_viewport y procesar_tecla son mis callbacks)
            Aplicacion aplicacion;
            // Los callbacks recuperan el estado de la ventana con glfwGetWindowUserPointer.
            glfwSetWindowUserPointer(ventana, &aplicacion);
            // Registro los callbacks de GLFW para que se llamen al cambiar el framebuffer o al presionar teclas.
            glfwSetFramebufferSizeCallback(ventana, ajustar_viewport);
            glfwSetKeyCallback(ventana, procesar_tecla);
            // Defino una regla de que en el futuro, cuando se llamen los callbacks, esperen a q se refresque la pantalla
            //cosa de q no se dibujen más cuadros x segundo de los q el monitor puede mostrar
            glfwSwapInterval(1);
            // configuro el área inicial d dibujo; el callback lo actualiza al cambiar
            glViewport(0, 0, kAncho, kAlto);

            // El administrador busca los recursos relativos a esta carpeta.
            ResourceManager recursos("assets");
            // Los shaders y las imagenes se cargan desde assets/. El shader de iluminacion comun se concatena con cada fragment shader.
            
            //arranco cargando los códigos fuentes de cada shader
            //los 3 argumentos de cada funcion son (nombre con el que voy a identificar los archivos, vertex shader para geometría, 
            //fragment shader para color)

            // Programa para la malla del terreno.
            const ShaderSource& fuente_terreno =
                recursos.load_shader_source("terreno", "shaders/terreno_lit.vs","shaders/terreno_lit.fs");

            // Programa para las piezas del modelo del avion.
            const ShaderSource& fuente_avion =
                recursos.load_shader_source("avion", "shaders/avion_lit.vs", "shaders/avion_lit.fs");

            // Programa para el cubemap/fondo y el suelo que continua a lo lejos.
            const ShaderSource& fuente_fondo =
                recursos.load_shader_source("fondo", "shaders/background.vs", "shaders/background_lit.fs");

            const ShaderSource& fuente_hud_lineas =
                recursos.load_shader_source("hud_lineas", "shaders/hud_lines.vs","shaders/hud_lines.fs");

            const ShaderSource& fuente_hud_texto =
                recursos.load_shader_source("hud_texto", "shaders/hud_text.vs","shaders/hud_text.fs");

            // Codigo GLSL compartido por los fragment shaders de la escena, calcula iluminacion, niebla, ajustes de color
            const std::string& iluminacion_comun =recursos.load_text("iluminacion", "shaders/iluminacion.glsl");
            // Version GLSL antepuesta al compilar cada programa.
            const std::string version_glsl = "#version 460 core\n";

            // Imagen del suelo; se comparte entre terreno y fondo.
            const ImageData& pasto = recursos.load_image("pasto", "textures/suelo/grass.png", true); // true: invierte filas para OpenGL.

            // Caras del cubemap en el orden esperado por Texture::load_cubemap.
            const std::array<const ImageData*, 6> caras_cielo{
                &recursos.load_image(
                    "cielo_derecha", "textures/skybox/right.png", false), // No invertir cubemap.
                &recursos.load_image(
                    "cielo_izquierda", "textures/skybox/left.png", false),
                &recursos.load_image(
                    "cielo_arriba", "textures/skybox/top.png", false),
                &recursos.load_image(
                    "cielo_abajo", "textures/skybox/bottom.png", false),
                &recursos.load_image(
                    "cielo_frente", "textures/skybox/front.png", false),
                &recursos.load_image(
                    "cielo_atras", "textures/skybox/back.png", false),
            };

            // Parametros fisicos del JetTrainer. Todo esto del dlfdm lo tomo de la librería y no lo modifico, solo lo uso para inicializar el FDM y el trim
            const dlfdm::AircraftParameters parametros =dlfdm::jettrainer::load_model();
            // El integrador usa el mismo paso fijo que el bucle principal, o sea q el movimiento del avion se actualiza a 120Hz (depende del tiempo simulado no del tiempo real)
            dlfdm::FDMSolver fdm(parametros, static_cast<float>(kPasoFijo));
            // El trim establece el estado inicial de vuelo y los mandos iniciales. InputHandler toma esos limites y ese neutro.
            // Condicion de equilibrio: ISA, 5000 m y 150 m/s.
            const dlfdm::TrimPoint trim = dlfdm::jettrainer::get_trim_condition(dlfdm::jettrainer::TrimCondition::kISA5000TAS150);
            
            /* Si quisiera cambiar la posicion inicial del avión tendría q hacer algo tipo
            dlfdm::AircraftState estado_inicial = trim.state;
            estado_inicial.inertial_position.x = 100.0f;   // 100 m al norte
            estado_inicial.inertial_position.y = 200.0f;   // 200 m al este
            y ahí un fdm.setState(estado_inicial); */

            fdm.setState(trim.state); // Posicion, velocidad y actitud iniciales.
            aplicacion.entradas.set_limits(parametros); // Limites fisicos de los mandos.
            aplicacion.entradas.set_controls(trim.controls); // Mandos iniciales de trim.
            aplicacion.entradas.set_neutral(trim.controls); // Neutro al soltar superficies.

            // objeto para el avión q voy a dibujar. uso piezas geometricas simples de primitives y lo arma
            Aircraft avion; //NO CONTROLA CÓMO VUELA, EL FDM LO HACE
            avion.init();

            // Configuracion geometrica del terreno: celdas, tamano, repeticion
            // de textura y parametros del generador procedural de alturas.
            constexpr unsigned int kCeldasTerreno = 512U; // Celdas por lado (513 vertices).
            constexpr float kPasoTerreno = 16.0f; // Metros entre nodos vecinos.
            constexpr float kTeselasTextura = 512.0f; // Repeticiones de textura por lado.
            // Ancho total de la grilla en metros.
            const float ancho_terreno = static_cast<float>(kCeldasTerreno) * kPasoTerreno;
            // Semilla, frecuencia y amplitud del ruido que define las alturas.
            const terreno::Alturas alturas(12345, 0.04f, 75.0f);
            Mesh mesh_terreno;

            // Convierte las alturas en triangulos y los carga a buffers de GPU. El grid genera los datos de la forma en la memoria
            //del programa. Mesh::load sube los datos a la GPU. Primero crea y carga el VBO con los vértices, desp
            //crea y carga el EBO con los índices, y finalmente arma el VAO que conecta ambos buffers y define los atributos de cada vértice.
            //Esto pasa 1 vez al inicial la escena, no cada vez q se dibuja un cuadro.
            mesh_terreno.load(terreno::grid(kCeldasTerreno, kPasoTerreno, alturas));

            // El cubo se usa como geometria envolvente para dibujar el cielo.
            Mesh mesh_cielo;
            mesh_cielo.load(primitives::cube());

            // Sube la imagen del pasto a una textura 2D.
            Texture textura_pasto;
            textura_pasto.load_2d(pasto);
            // Combina las seis imagenes en una textura cubemap.
            Texture textura_cielo;
            textura_cielo.load_cubemap(caras_cielo); //organiza las imágenes q ya había cargado como un cubo

            // Compilacion de shaders: si cualquiera falla, se detiene el inicio para informar el error en vez de dibujar una escena incompleta.
            Shader shader_terreno;
            Shader shader_avion;
            Shader shader_fondo;
            // Cada programa combina su vertex shader, version, iluminacion comun y su fragment shader especifico.
            //se compila y se enlaza cada shader para poder usarlo al dibujar, lo hago en Shader.cpp
            const bool shaders_correctos = shader_terreno.compile_from_sources(
                    fuente_terreno.vs,
                    {version_glsl, iluminacion_comun, fuente_terreno.fs}) &&
                shader_avion.compile_from_sources(
                    fuente_avion.vs,
                    {version_glsl, iluminacion_comun, fuente_avion.fs}) &&
                shader_fondo.compile_from_sources(
                    fuente_fondo.vs,
                    {version_glsl, iluminacion_comun, fuente_fondo.fs});
            if (!shaders_correctos) {
                throw std::runtime_error(
                    "No se pudieron compilar todos los shaders de la escena.");
            }

            // El HUD dibuja los instrumentos sobre la escena (acá solo lo compilo igual no lo dibujo). Se compila con sus propios shaders (lineas y texto instanciados) y arma su fuente bitmap.
            Hud hud;
            if (!hud.init(fuente_hud_lineas, fuente_hud_texto)) {
                throw std::runtime_error(
                    "No se pudieron compilar los shaders del HUD.");
            }

            // Convierte el estado inicial NED a coordenadas de la escena OpenGL.
            const FlightData posicion_inicial = to_world(fdm.getState());
            // Fija la altura base del terreno respecto del avion al iniciar.
            const float altura_suelo = posicion_inicial.position.y - kAlturaTerrenoBajoAvion;
            // Centra la grilla bajo la posicion inicial del avion en X y Z.

            const glm::vec2 origen_terreno(
                posicion_inicial.position.x - ancho_terreno * 0.5f,
                posicion_inicial.position.z - ancho_terreno * 0.5f);

            // Matriz que mueve el terreno desde su origen local a la posicion inicial del avión. Se usa para dibujar la grilla y para calcular el contacto con el suelo.
            const glm::mat4 modelo_terreno = glm::translate(
                glm::mat4(1.0f),
                glm::vec3(origen_terreno.x, altura_suelo, origen_terreno.y));

            // Usa las mismas alturas y dimensiones para que el contacto coincida
            // con la superficie que se ve dibujada.
            const GroundContact contacto_terreno(
                alturas, kCeldasTerreno, kPasoTerreno,
                origen_terreno, altura_suelo);
            // Metros de mundo que representa cada repeticion de textura del fondo.
            const float metros_por_tesela = ancho_terreno / kTeselasTextura;

            // Circuito de checkpoints: cinco puertas alrededor de la posición inicial. El Tracker lleva el orden y detecta los cruces; Circuit
            // construye los marcos visuales que se dibujan con el shader iluminado.
            const std::vector<circuito::Gate> puertas =
                construir_circuito(posicion_inicial.position);

            circuito::Tracker circuito(puertas); //inicializo el tracker q lleva la lógica del recorrido
            circuito::Circuit circuit_visual;// esto es para dibujar las barras de las puertas, no tiene nada q ver con la lógica del recorrido
            circuit_visual.init(puertas);

            // CAMBIAR ESTOS VALORES modifica color/direccion de la luz, ambiente, niebla y correccion gamma para todos los objetos.
            Iluminacion iluminacion{
                glm::normalize(glm::vec3(0.5f, 0.65f, 0.45f)), // Direccion normalizada del sol.
                glm::vec3(0.70f, 0.68f, 0.64f), // Color de la luz directa.
                glm::vec3(0.30f, 0.32f, 0.36f), // Color e intensidad ambiente.
                calcular_color_horizonte(caras_cielo), // Niebla acorde al cielo.
                1800.0f, // Distancia caracteristica de visibilidad de la niebla.
                true, // Aplicar correccion gamma en el shader.
            };

            //buscan y guardan dónde están las variables de iluminación dentro de cada shader, los valores de luz se mandan más adelante
            //la lista de uniforms está escrita una sola vez en iluminacion.glsl pero cada shader tiene su propia copia de esas variables, por eso hay q buscarlas en cada shader
            const UbicacionesIluminacion luz_terreno =
                buscar_ubicaciones_iluminacion(shader_terreno);
            const UbicacionesIluminacion luz_avion =
                buscar_ubicaciones_iluminacion(shader_avion);
            const UbicacionesIluminacion luz_fondo =
                buscar_ubicaciones_iluminacion(shader_fondo);

            // Cacheo ubicaciones de matrices y parametros p mandarlos desp
            const int terreno_modelo = shader_terreno.loc("uModel"); // Modelo local -> mundo.
            const int terreno_vista = shader_terreno.loc("uView"); // Mundo -> camara.
            const int terreno_proyeccion = shader_terreno.loc("uProjection"); // Camara -> pantalla.
            const int terreno_teselas = shader_terreno.loc("uTeselas"); // Repeticion del pasto.
            const int avion_modelo = shader_avion.loc("uModel"); // Transformacion de cada pieza.
            const int avion_vista = shader_avion.loc("uView"); // Mundo -> camara.
            const int avion_proyeccion = shader_avion.loc("uProjection"); // Camara -> pantalla.
            const int avion_matriz_normal = shader_avion.loc("uMatNormal"); // Transforma normales.
            const int avion_kd = shader_avion.loc("uMaterial.kd"); // Componente difusa.
            const int avion_ka = shader_avion.loc("uMaterial.ka"); // Componente ambiente.
            const int avion_ks = shader_avion.loc("uMaterial.ks"); // Componente especular.
            const int avion_ns = shader_avion.loc("uMaterial.ns"); // Tamano del brillo especular.
            const int fondo_vista = shader_fondo.loc("uView"); // Orientacion de camara, sin traslacion.
            const int fondo_proyeccion = shader_fondo.loc("uProjection"); // Perspectiva.
            const int fondo_altura_suelo = shader_fondo.loc("uAlturaSuelo"); // Base del suelo lejano.
            const int fondo_metros_tesela =
                shader_fondo.loc("uMetrosTesela"); // Escala de textura del fondo.

            // ALGORITMOS DE VISUALIZACIÓN! Z BUFFER Y BACK-FACE CULLING
            glEnable(GL_DEPTH_TEST); // Oculta fragmentos que quedan atras de otros.
            glEnable(GL_CULL_FACE); // No dibuja caras orientadas hacia atras.

            std::cout
                << "Escena 3D iniciada con el modelo visual de entrenamiento.\n"
                << "WASD: baston (cabeceo y alabeo) | Flechas: potencia y timon\n"
                << "Espacio: pausa | F: alambre | C: cambiar vista | Escape: salir\n"
                << "Vistas: orbital, persecucion y cabina (tecla C)\n"
                << "Circuito: atraviesa las 5 puertas de colores en orden\n"
                << "Mouse izquierdo: orbitar | mouse derecho: acercar/alejar\n";

            double anterior = glfwGetTime(); // Marca de tiempo del cuadro previo.
            double acumulador = 0.0; // Tiempo pendiente de consumir en pasos del FDM.
            double tiempo_telemetria = 0.0; // Cuenta cuando toca refrescar el titulo.
            bool en_contacto_terreno = false; // Estado que se muestra en telemetria.
            std::vector<RenderItem> piezas_avion; //creo una lista vcía donde se van a preparar los datos para dibujarlas
            piezas_avion.reserve(7U); // reservo espacio en memoria para 7 piezas del avión (ala, empenaje, fuselaje, etc)
            
            std::vector<RenderItem> barras_circuito; //idem para las barras de la puerta
            barras_circuito.reserve(circuit_visual.bar_count()); // 4 barras por puerta

            while (glfwWindowShouldClose(ventana) == GLFW_FALSE) {
                //al iniciar la ventana yo configuré setframebuffersizecallback y setkeycallback para q se llamen mis funciones cuando 
                //se cambie el tamaño de la ventana o se presione una tecla, y acá le digo a glfw q atienda esos eventos
                glfwPollEvents();

                // El tiempo entre cuadros se limita para evitar que una pausa del sistema cause una recuperacion enorme de la simulacion.
                const double ahora = glfwGetTime();
                // Delta real no negativo y limitado al maximo configurado arriba.
                const double frame_dt = std::clamp(ahora - anterior, 0.0, kMaxTiempoPorCuadro);
                anterior = ahora; // Esta lectura es la referencia del proximo cuadro.

                // Lee las teclas mantenidas para actualizar los mandos del avion, frame_dt es el tiempo
                //q pasó desde el cuadro anterior y determina cuánto cambian los mandos

                //ESTO NO CAMBIA LA POSICION DEL AVIÓN TODAVÍA, ESO SE HACE EN FDM.update() MÁS ABAJO, ESTO SOLO CAMBIA LOS MANDOS DEL AVIÓN    
                aplicacion.entradas.update(ventana, static_cast<float>(frame_dt));


                if (aplicacion.entradas.paused()) {
                    // Al pausar se descarta tiempo pendiente para que no haya salto al reanudar.
                    acumulador = 0.0;
                } else {
                    acumulador += frame_dt;
                  // El FDM siempre avanza con paso fijo; pueden ejecutarse cero, uno o varios pasos durante un cuadro renderizado.

                    while (acumulador >= kPasoFijo) {
                        // Posicion del avion ANTES del paso, para detectar el cruce de puertas entre esta posicion y la siguiente.
                        const glm::vec3 pos_anterior =to_world(fdm.getState()).position;

                        // Integra las ecuaciones del avion un paso usando los mandos actuales.
                        fdm.update(aplicacion.entradas.controls());
                        // Se copia el estado porque el contacto con suelo puede corregirlo.
                        dlfdm::AircraftState estado_corregido = fdm.getState();
                        // El contacto necesita posicion y orientacion expresadas en el mundo.
                        const FlightData posicion_corregida = to_world(estado_corregido);
                        const glm::mat4 orientacion_corregida = orientacion_vuelo(posicion_corregida);
                        // Corrige penetracion y velocidad hacia abajo si toca la superficie.
                        //implementado en groundcontact.cpp, usa la grilla de alturas para ver si el avión está por abajo del terreno y lo corrige
                        en_contacto_terreno = contacto_terreno.resolve(
                            estado_corregido,
                            despeje_avion(orientacion_corregida));
                        if (en_contacto_terreno) {
                            // Guarda en el solver el estado que ya fue corregido.
                            fdm.setState(estado_corregido);
                        }

                        // Detecta el cruce de puertas entre la posicion anteriory la corregida, informa el evento por consola
                        const circuito::Event evento = circuito.update(pos_anterior, posicion_corregida.position);
                        if (evento == circuito::Event::Passed) {
                            std::cout << "[Circuito] puerta " << circuito.passed()
                                      << '/' << circuito.total() << " atravesada\n";
                        } else if (evento == circuito::Event::WrongOrder) {
                            std::cout << "[Circuito] puerta fuera de orden ignorada\n";
                        } else if (evento == circuito::Event::Missed) {
                            std::cout << "[Circuito] se paso por el costado de la puerta\n";
                        }

                        // Consume exactamente un paso de la deuda de simulacion.
                        acumulador -= kPasoFijo;
                    }
                }

                // Toma el ultimo estado del fdm (angulos, pos, velocidad) para calcular pose visual y camara
                // con el & solo consulto sin hacer copia
                const dlfdm::AircraftState& estado = fdm.getState();
                const FlightData mundo = to_world(estado);
                const glm::mat4 orientacion = orientacion_vuelo(mundo);
                // Actualiza el modelo del avion con posicion, actitud y escala en metros
                avion.set_pose(
                    mundo.position, orientacion,
                    kEscalaAvionMetros);
                // Le doy a la cámara la posicion y orientacion del avion, y el comando de la camara (orbitar, acercar/alejar, etc) para q se mueva la camara
                aplicacion.camara.update(mundo.position, orientacion, leer_comando_camara(ventana, aplicacion));

                // Convierte el estado del FDM a los instrumentos del HUD (grados, metros y m/s). La velocidad vertical sale de la derivada NED
                // (z apunta hacia abajo, por eso se niega para "sube = positivo").
                HudState hud_estado;
                hud_estado.pitch_deg   = glm::degrees(estado.theta);
                hud_estado.roll_deg    = glm::degrees(estado.phi);
                hud_estado.heading_deg = glm::degrees(estado.psi);
                hud_estado.altitude_m  = -estado.inertial_position.z;
                hud_estado.speed_ms    = glm::length(estado.body_velocity);
                hud_estado.vspeed_ms   = -fdm.get_state_dot().ned_position_dot.z; //rapidez total a partir de las 3 componentes de velocidad
                hud_estado.checkpoints_passed =
                    static_cast<int>(circuito.passed());
                hud_estado.checkpoints_total =
                    static_cast<int>(circuito.total());

                // Minimapa: estado de cada checkpoint y posicion/direccion del avion.
                hud_estado.puertas_minimapa.clear(); //creo q esto es medio redundante pq ya l creé vacío arriba
                hud_estado.puertas_minimapa.reserve(circuito.total());
                const std::vector<circuito::Gate>& puertas = circuito.gates();
                for (std::size_t i = 0; i < puertas.size(); ++i) {
                    circuito::Estado estado_puerta; //variable de tipo Estado (un enum con 3 opciones)

                    if (i < circuito.next_index()) {
                        estado_puerta = circuito::Estado::Pasada;
                    } else if (i == circuito.next_index()) {
                        estado_puerta = circuito::Estado::Siguiente;
                    } else {
                        estado_puerta = circuito::Estado::Futura;
                    }

                    hud_estado.puertas_minimapa.push_back({puertas[i].pos.x, puertas[i].pos.z, circuito::color_estado(estado_puerta)});
                }

                //DÓNDE ESTÁ EL AVIÓN EN EL MUNDO 
                hud_estado.avion_x = mundo.position.x;
                hud_estado.avion_z = mundo.position.z;
                //ese vec4 representa a donde apunta el avión en coordenadas locales (convención del modelo. En Aircraft construyo la nariz del avión). 
                //apuntando a -Z y el CameraSystem tamb lo define así. Lo multiplico por la matriz de orientacion 
                //para pasarlo a coordenadas del mundo (a donde posta apunta) y luego lo convierto a vec3 descartando la componente w
                const glm::vec3 morro = glm::vec3(orientacion * glm::vec4(0.0f, 0.0f, -1.0f, 0.0f));
                //HACIA DÓNDE APUNTA EL AVIÓN (f es forward)
                hud_estado.avion_fx = morro.x;
                hud_estado.avion_fz = morro.z;
                hud.set_state(hud_estado);

                // La posición y dirección para el hud se actualiza en cada frame, pero la telemetría se actualiza
                //cada 0.25 segundos. Dependiendo de la cantidad de FPS, pasan varios frames antes de q se refresque
                tiempo_telemetria += frame_dt;
                if (tiempo_telemetria >= kIntervaloTelemetria) {
                    tiempo_telemetria = 0.0; // Reinicia el contador tras actualizar.
                    actualizar_telemetria(
                        ventana, estado, aplicacion.entradas.controls(),
                        aplicacion.entradas.paused(),
                        en_contacto_terreno,
                        aplicacion.camara.mode_name(),
                        circuito.passed(), circuito.total());
                }

                // El modo se elige con F; afecta a terreno, avion y cubo del fondo. GL_FRONT_AND_BACK indica q el modo se aplica a los poligonos
                //q miran adelante y los de atras tamb.
                glPolygonMode(GL_FRONT_AND_BACK, aplicacion.wireframe ? GL_LINE : GL_FILL);
                // Limpia imagen y buffer de profundidad antes de empezar el frame.
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

                // obtengo referencia a los datos de la camara para pasarselos a los shaders, view y projection son matrices 4x4
                const CameraData& camara = aplicacion.camara.data();
                // la vista se transforma al punto de vista de la cámara. al quedarse con la parte 3x3 elimino la traslación y me quedc con la
                //rotación. Como para q el cielo vaya rotando con la cámara pero no se mueva de lugar, sino el cielo se movería con la posición del avión
                const glm::mat4 vista_sin_traslacion = glm::mat4(glm::mat3(camara.view));
                // La inversa de view contiene la posicion del ojo en coordenadas mundo.
                const glm::vec3 ojo =glm::vec3(glm::inverse(camara.view)[3]);

                // Orden de dibujo: cielo/fondo, terreno y luego piezas del avion. El cielo no escribe profundidad para no tapar objetos
                glDepthMask(GL_FALSE);
                glDisable(GL_CULL_FACE); //esto es para q no me descarte las caras traseras del cubo, porque necesito ver sus caras interiores ya q estoy adentro 

                // Activa el shader que pinta cubemap y suelo lejano.
                shader_fondo.use();
                // Al fondo se le pasa una vista sin posicion, pero la perspectiva normal

                //le paso al set uniform la ubicacion de la variable en el shader y el valor que quiero q tenga, en este caso la vista sin traslacion
                shader_fondo.set_uniform(fondo_vista, vista_sin_traslacion);
                shader_fondo.set_uniform(fondo_proyeccion, camara.projection);
                // Estos valores hacen coincidir el suelo lejano con el terreno cercano.
                shader_fondo.set_uniform(fondo_altura_suelo, altura_suelo);
                shader_fondo.set_uniform(fondo_metros_tesela, metros_por_tesela);
                //carga varios uniforms de iluminacion en el shader q le paso
                enviar_iluminacion(shader_fondo, luz_fondo, iluminacion, ojo);

                //asigno determinadas texturas a las unidades de textura 0 y 1, para q el shader_fondo pueda acceder a ellas
                textura_cielo.bind(0U); // cubemap del cielo.
                textura_pasto.bind(1U); // pasto para el suelo lejano.
                glBindVertexArray(mesh_cielo.vao()); // Selecciono el valo del cubo del cielo, para q opengl sepa de donde sacar sus vertices e indices
                // Dibuja los triangulos indexados del cubo. los índices forman triángulos, el coint dice cuantos indices dibujar
                //durante este drawelements, el shader de fondo usa la direccion de cada pfrafmento para decidir qué textura usar
                //a eso lo decide la gpu cuando ejecuta la funcion. Al procesar cada fragmento q cubre el cubo, ejecuta el main del fragment shader
                //background_lit.fs, que toma la dirección del fragmento y decide si es cielo o pasto y devuelve el color final de ese fragmento
                glDrawElements(GL_TRIANGLES, mesh_cielo.count(), GL_UNSIGNED_INT, nullptr); //es nullpq arrajco desde el inicio de buffer de indices

                glDepthMask(GL_TRUE); // Restaura escritura de profundidad para objetos.
                glEnable(GL_CULL_FACE); // Restaura el descarte de caras traseras.

                // Pinta la malla de terreno con las matrices y luz de la escena.
                shader_terreno.use();
                shader_terreno.set_uniform(terreno_modelo, modelo_terreno);
                shader_terreno.set_uniform(terreno_vista, camara.view);
                shader_terreno.set_uniform(terreno_proyeccion, camara.projection);
                shader_terreno.set_uniform(terreno_teselas, kTeselasTextura);
                enviar_iluminacion(shader_terreno, luz_terreno, iluminacion, ojo);

                textura_pasto.bind(0U); // sobreescribo la textura del cielo con la del pasto, porque el shader del terreno busca su textura en la Unidad 0
                glBindVertexArray(mesh_terreno.vao()); // Selecciona la malla del terreno.
                glDrawElements(
                    GL_TRIANGLES, mesh_terreno.count(),
                    GL_UNSIGNED_INT, nullptr);

                // Recolecta las mallas/materiales actuales de las piezas del avion.
                avion.collect(piezas_avion);
                shader_avion.use();
                shader_avion.set_uniform(avion_vista, camara.view);
                shader_avion.set_uniform(avion_proyeccion, camara.projection);
                enviar_iluminacion(shader_avion, luz_avion, iluminacion, ojo);
                // Dibuja las piezas del avion (cada una con su modelo y material).
                dibujar_items(shader_avion, piezas_avion, avion_modelo,
                    avion_matriz_normal, avion_kd, avion_ka, avion_ks, avion_ns);

                // Dibuja las puertas del circuito con el mismo shader iluminado del avion. La puerta siguiente se marca en verde antes de
                // dibujar, para que el orden sea visible en pantalla.
                circuit_visual.set_next(circuito.next_index());
                circuit_visual.collect(barras_circuito);
                dibujar_items(shader_avion, barras_circuito, avion_modelo,
                    avion_matriz_normal, avion_kd, avion_ka, avion_ks, avion_ns);

                // El HUD se dibuja ULTIMO, en una segunda pasada con proyeccion ortografica en pixeles: queda siempre por encima de la escena.
                int fb_w = 0;
                int fb_h = 0;
                glfwGetFramebufferSize(ventana, &fb_w, &fb_h);
                hud.draw(fb_w, fb_h);

                // Presenta el frame terminado y alterna el buffer visible.
                glfwSwapBuffers(ventana);
            }
        }
    } catch (const std::exception& error) {
        // Los errores de carga/compilacion/ejecucion se reportan y cambian el exit code.
        std::cerr << "Error al iniciar o ejecutar la escena: "
                  << error.what() << '\n';
        resultado = 1;
    }

    // Libera primero la ventana/contexto y despues el sistema GLFW.
    glfwDestroyWindow(ventana);
    glfwTerminate();
    // 0 indica salida normal; 1 indica fallo al iniciar o ejecutar la escena.
    return resultado;
}
