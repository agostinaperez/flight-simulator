// SIN #version (se concatena "#version" + iluminacion.glsl + este archivo)
//decide el color de cada píxel en función de si es cielo o suelo y aplica iluminación y niebla

in vec3 vDireccion;

layout (binding = 0) uniform samplerCube uCielo;        // el cubemap del cielo
layout (binding = 1) uniform sampler2D   uTexturaSuelo; // la textura del terreno

uniform float uAlturaSuelo;                // altura del plano que continúa el terreno
uniform float uMetrosTesela;               // metros que cubre una tesela de la textura

out vec4 FragColor;

void main()
{
    vec3 d = normalize(vDireccion);
    //hay un temilla acá y es que yo estoy adentro de un mismo cubo, pero el shader consulta 2 texturas diferentes
    //el pasto no es otra cara del cubemap sino q es una textura aparte q dibujo sobre la mitad de abajo del mimso cubo
    //por eso acá pongo las coordenadas UV y en las caras del cielo no
    if (d.y < 0.0) {
        // Suelo. iluminado con misma función y usando el mismo material que la malla del terreno, para
        //que no se distinga el borde de la ventana de terreno
        float t  = (uOjo.y - uAlturaSuelo) / max(-d.y, 1.0e-4);
        vec3  P  = uOjo + t * d; // El rayo P(t) = uOjo + t·d contra el plano y = uAlturaSuelo

        Material m;
        //texture es una función q ya viene con GLSL q hace una búsqueda de texel y devuelve el color muestreado según la
        //textura, las coordenadas y los parámetros
        m.kd = a_lineal(texture(uTexturaSuelo, P.xz / uMetrosTesela).rgb); //le paso el sampler 2d de la textura, P.xz/uMetrostesela es las coords UV dentro de la textura
        m.ka = m.kd;                  // ambiente del mismo color base
        //la division poe uMetrosTesela es para indicar cuántos metros representa cada repetición de la textura. Me lo devuelve en RGBA pero yo tomo solo RGB
        m.ks = vec3(0.0);                  // mate, como el pasto
        m.ns = 1.0;

        //llamo al iluminacion.glsl
        vec3 color = iluminar(P, vec3(0.0, 1.0, 0.0), m); // normal de plano horizontal
        color = aplicar_niebla(color, P);  // hacia el horizonte, t crece y f -> 1

        FragColor = vec4(uCorreccion ? a_srgb(color) : color, 1.0);
    } else {
        //CIELO
        //como acá sí uso la textura posta del cubemap, simplemente le paso la dirección para q sepa q cara leer
        vec3 cielo = a_lineal(texture(uCielo, vDireccion).rgb);  // el cubemap está en sRGB

        // La niebla del cielo solo en los primeros grados de elevación, para que a elevación cero (d.y = 0) cielo y suelo tengan el mismo color. Con
        // smoothstep(0, 0.10, d.y) la transición cubre ~5.7°.
        float f = 1.0 - smoothstep(0.0, 0.10, d.y);
        vec3 color = mix(cielo, uNieblaColor, f);

        FragColor = vec4(uCorreccion ? a_srgb(color) : color, 1.0);
    }
}
