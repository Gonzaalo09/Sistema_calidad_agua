#ifndef MODEM_HTTP_PARSE_H
#define MODEM_HTTP_PARSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Interpretación de las respuestas HTTP del SIM7600G, sin hardware ni ESP-IDF: se prueba en el PC (test_host/).
// Fuentes: SIM7500_SIM7600 Series AT Command Manual V3.00, 13.2.4-13.2.6; HTTP(S) Application Note V3.00.

#define MODEM_HTTPREAD_TAM_LINEA 32 // bytes; la línea más larga que interesa es "+HTTPREAD: DATA,<n>" (unos 22 B)

/** @brief Qué es una línea de la respuesta de AT+HTTPREAD, y resultado de alimentar el lector. */
typedef enum
{
    MODEM_HTTPREAD_SIGUE, // línea sin interés (OK, vacía, eco); el lector necesita más bytes
    MODEM_HTTPREAD_DATOS, // cabecera de datos: detrás vienen n bytes en binario
    MODEM_HTTPREAD_FIN,   // "+HTTPREAD: 0": no hay más datos
    MODEM_HTTPREAD_ERROR  // ERROR o +CME ERROR; en el lector, también datos que no cabían
} modem_httpread_res_t;

/** @brief Estado del lector de la respuesta de AT+HTTPREAD. Lo rellena modem_httpread_iniciar. */
typedef struct
{
    uint8_t *buf;                         // destino de los datos
    size_t tam;                           // bytes que caben en buf
    size_t leidos;                        // bytes de datos copiados a buf
    size_t faltan;                        // bytes de datos pendientes del bloque en curso; 0 = modo texto
    bool desbordado;                      // llegaron más datos de los que caben en buf
    char linea[MODEM_HTTPREAD_TAM_LINEA]; // línea de texto en curso
    size_t n_linea;                       // caracteres acumulados en linea
} modem_httpread_t;

/**
 * @brief Extrae el código y la longitud del aviso "+HTTPACTION: <método>,<código>,<longitud>".
 *
 * @param resp Texto recibido, terminado en '\0'; el aviso puede ir precedido del OK del comando.
 * @return true si el aviso está y tiene los tres campos; false en otro caso (las salidas no se tocan).
 */
bool modem_parse_httpaction(const char *resp, int *codigo_out, uint32_t *datalen_out);

/**
 * @brief Clasifica una línea de la respuesta de AT+HTTPREAD, sin "\r\n".
 *
 * Acepta las dos formas de la cabecera de datos: "+HTTPREAD: DATA,<n>" (app note) y "+HTTPREAD: <n>" (manual, 13.2.6).
 *
 * @param[out] n_out Bytes de datos que siguen a la cabecera; 0 si la línea no es una cabecera de datos.
 * @return MODEM_HTTPREAD_DATOS, MODEM_HTTPREAD_FIN ("+HTTPREAD: 0"), MODEM_HTTPREAD_ERROR (ERROR, +CME ERROR)
 *         o MODEM_HTTPREAD_SIGUE (cualquier otra línea).
 */
modem_httpread_res_t modem_parse_httpread(const char *linea, size_t *n_out);

/** @brief Prepara el lector para una respuesta nueva, con los datos destinados a buf (tam bytes). */
void modem_httpread_iniciar(modem_httpread_t *lector, uint8_t *buf, size_t tam);

/**
 * @brief Procesa n bytes de la respuesta de AT+HTTPREAD, llegados en trozos de cualquier tamaño.
 *
 * Tras cada cabecera de datos copia exactamente sus <n> bytes sin interpretarlos: un binario puede contener
 * "OK\r\n", "ERROR\r\n" o "+HTTPREAD: 0". Los datos que no caben en buf se descartan sin perder el hilo de la
 * respuesta, y el resultado final es MODEM_HTTPREAD_ERROR.
 *
 * @return MODEM_HTTPREAD_SIGUE (faltan bytes), MODEM_HTTPREAD_FIN (llegó "+HTTPREAD: 0"; lector->leidos bytes
 *         en buf) o MODEM_HTTPREAD_ERROR.
 */
modem_httpread_res_t modem_httpread_alimentar(modem_httpread_t *lector, const uint8_t *datos, size_t n);

#endif
