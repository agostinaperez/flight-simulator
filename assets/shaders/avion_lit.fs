// Fragment shader de la aeronave ILUMINADA
// El material de cada pieza llega por uniform (struct Material uMaterial)
// kd y ka son colores sRGB; ks y ns son fracciones/brillo (no se convierten a lineal)

//la gpu lo ejecuta cuando dibuja la malla, para cada fragmento
in vec3 vPosMundo;
in vec3 vNormalMundo;

uniform Material uMaterial;

out vec4 FragColor;

void main()
{
    vec3 N = normalize(vNormalMundo); //preparo la normal (me viene del vertex shader)

    Material m; //armo los parámetros del material, los recibe del C++
    m.kd = a_lineal(uMaterial.kd);         // el color difuso está en sRGB -> lineal
    m.ka = a_lineal(uMaterial.ka);         // el color ambiente está en sRGB -> lineal
    m.ks = uMaterial.ks;                   // fracción de luz: ya es lineal
    m.ns = uMaterial.ns;

    vec3 color = iluminar(vPosMundo, N, m);
    color = aplicar_niebla(color, vPosMundo);
//defino el color iluminado con corrección gamma si es q está configurado así
    FragColor = vec4(uCorreccion ? a_srgb(color) : color, 1.0);
}
