// Este archivo se concatena (vía glShaderSource con varias cadenas) entre "#version" y el código propio de cada
// fragment shader. Así la iluminación y la niebla existen UNA sola vez en el proyecto y todos los shaders usan la MISMA función
// pq si alguno usara otra fórmula u otros valores, se notaría en el borde

// Cada PROGRAMA tiene sus propios uniforms aunque se llamen igual en otros shaders
uniform vec3  uSolDir;         // dirección HACIA el sol, en mundo, normalizada
uniform vec3  uSolColor;       // color e intensidad del sol (lineal)
uniform vec3  uAmbiente;       // luz ambiente (lineal)
uniform vec3  uOjo;            // posición de la cámara, en mundo
uniform vec3  uNieblaColor;    // color del horizonte del cielo (LINEAL)
uniform float uVisibilidad;    // distancia a la que la niebla llega al 63%
uniform bool  uCorreccion;     // activar/desactivar la corrección gamma (tecla G)

// Material es los coeficientes del modelo de Phong. Coincide con el struct Material del lado del CPU (Material.h), así se puede pasar por uniform como
// `uniform Material uMaterial;` y direccionar cada campo con "uMaterial.kd", "uMaterial.ka", etc.
struct Material {
    vec3  kd;                  // coeficiente difuso
    vec3  ka;                  // coeficiente ambiente
    vec3  ks;                  // coeficiente especular
    float ns;                  // exponente especular (el "brillo")
};

// iluminar es el modelo de Phong con UNA luz direccional (el sol). P y N en coordenadas de mundo, N normalizada. Devuelve ambiente + difusa + especular.
vec3 iluminar(vec3 P, vec3 N, Material m)
{
    vec3 L = uSolDir;                       // direccional: la misma en todo punto
    vec3 V = normalize(uOjo - P);           // hacia el ojo

    float NdotL = max(dot(N, L), 0.0);      // < 0 es q la cara mira para otro lado

    vec3 ambiente  = uAmbiente * m.ka;
    vec3 difusa    = uSolColor * m.kd * NdotL;
    vec3 especular = vec3(0.0);
    if (NdotL > 0.0) {
        vec3 R = reflect(-L, N);            // -L: la luz INCIDENTE, hacia la superficie
        especular = uSolColor * m.ks * pow(max(dot(R, V), 0.0), m.ns);
    }
    return ambiente + difusa + especular;
}

// niebla exponencial. Mezcla el color ya iluminado con el color de la niebla según la distancia al ojo. Se aplica DESPUÉS de la iluminación
// (la niebla es un color que no se ilumina). d = uVisibilidad => 63% de niebla.
vec3 aplicar_niebla(vec3 color, vec3 P)
{
    float d = length(P - uOjo);
    float f = 1.0 - exp(-d / uVisibilidad);
    return mix(color, uNieblaColor, f);
}

// Corrección gamma
const float GAMMA = 2.2;
vec3 a_lineal(vec3 c) { return pow(c, vec3(GAMMA)); }       // sRGB -> lineal
vec3 a_srgb(vec3 c)   { return pow(c, vec3(1.0 / GAMMA)); } // lineal -> sRGB
