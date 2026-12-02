#ifndef OTA_DECISION_H
#define OTA_DECISION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Lectura de la versión y decisión de descargar, sin hardware ni ESP-IDF: se prueba en el PC (test_host/).

/**
 * @brief Lee una versión: un entero decimal positivo, con o sin espacios y saltos de línea alrededor.
 *
 * @param texto No hace falta que termine en '\0': se leen n bytes.
 * @return true con la versión en *version_out; false si está vacío, lleva otra cosa que cifras (letras, signo),
 *         vale 0 o no cabe en uint32_t (*version_out no se toca).
 */
bool ota_parse_version(const char *texto, size_t n, uint32_t *version_out);

/**
 * @brief Decide si hay que descargar la versión del servidor.
 *
 * @param invalida Versión de la última imagen que se marcó inválida; 0 = ninguna.
 * @return true si la del servidor es mayor que la actual y distinta de la inválida: tras un rollback, la versión
 *         que ya falló no se vuelve a descargar en cada ciclo.
 */
bool ota_hay_que_descargar(uint32_t servidor, uint32_t actual, uint32_t invalida);

#endif
