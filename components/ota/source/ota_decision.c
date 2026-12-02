/*
 * Lectura de la versión del firmware (version.txt y descripción de la imagen) y decisión de descargar, sin hardware ni ESP-IDF.
 */
#include "ota_decision.h"

/** @brief Espacio, tabulador, retorno de carro o salto de línea. */
static bool es_blanco(char c)
{
    return (c == ' ') || (c == '\t') || (c == '\r') || (c == '\n');
}

bool ota_parse_version(const char *texto, size_t n, uint32_t *version_out)
{
    size_t i = 0;
    uint64_t version = 0;

    while ((i < n) && es_blanco(texto[i]))
    {
        i++;
    }
    while ((i < n) && (texto[i] >= '0') && (texto[i] <= '9'))
    {
        version = version * 10 + (uint64_t)(texto[i] - '0');
        if (version > UINT32_MAX)
        {
            return false;
        }
        i++;
    }
    while ((i < n) && es_blanco(texto[i]))
    {
        i++;
    }

    // version == 0 cubre también el texto sin cifras
    if ((i != n) || (version == 0))
    {
        return false;
    }

    *version_out = (uint32_t)version;
    return true;
}

bool ota_hay_que_descargar(uint32_t servidor, uint32_t actual, uint32_t invalida)
{
    return (servidor > actual) && (servidor != invalida);
}
