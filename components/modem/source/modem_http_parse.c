/*
 * Interpretación de las respuestas HTTP del SIM7600G (+HTTPACTION y +HTTPREAD), sin hardware ni ESP-IDF.
 * Fuentes: SIM7500_SIM7600 Series AT Command Manual V3.00, 13.2.4-13.2.6; HTTP(S) Application Note V3.00.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "modem_http_parse.h"

#define PREFIJO_HTTPACTION "+HTTPACTION:"
#define PREFIJO_HTTPREAD "+HTTPREAD:"
#define PREFIJO_DATOS "DATA,"
#define PREFIJO_CME "+CME ERROR"

bool modem_parse_httpaction(const char *resp, int *codigo_out, uint32_t *datalen_out)
{
    const char *p = strstr(resp, PREFIJO_HTTPACTION);
    int metodo;
    int codigo;
    long datalen;

    if ((p == NULL) || (sscanf(p + strlen(PREFIJO_HTTPACTION), "%d,%d,%ld", &metodo, &codigo, &datalen) != 3))
    {
        return false;
    }
    if (datalen < 0)
    {
        return false;
    }

    *codigo_out = codigo;
    *datalen_out = (uint32_t)datalen;
    return true;
}

modem_httpread_res_t modem_parse_httpread(const char *linea, size_t *n_out)
{
    const char *p;
    char *fin;
    bool con_data = false;
    unsigned long n;

    *n_out = 0;

    if ((strcmp(linea, "ERROR") == 0) || (strncmp(linea, PREFIJO_CME, strlen(PREFIJO_CME)) == 0))
    {
        return MODEM_HTTPREAD_ERROR;
    }
    if (strncmp(linea, PREFIJO_HTTPREAD, strlen(PREFIJO_HTTPREAD)) != 0)
    {
        return MODEM_HTTPREAD_SIGUE;
    }

    p = linea + strlen(PREFIJO_HTTPREAD);
    while (*p == ' ')
    {
        p++;
    }
    if (strncmp(p, PREFIJO_DATOS, strlen(PREFIJO_DATOS)) == 0)
    {
        con_data = true;
        p += strlen(PREFIJO_DATOS);
    }

    // isdigit antes de strtoul: strtoul aceptaría espacios y signo. "+HTTPREAD: LEN,<n>" se queda aquí
    if (!isdigit((unsigned char)*p))
    {
        return MODEM_HTTPREAD_SIGUE;
    }
    n = strtoul(p, &fin, 10);
    if (*fin != '\0')
    {
        return MODEM_HTTPREAD_SIGUE;
    }

    // Sin "DATA,", el 0 es el final de la respuesta y cualquier otro número, una cabecera de datos (13.2.6)
    if (!con_data && (n == 0))
    {
        return MODEM_HTTPREAD_FIN;
    }
    *n_out = (size_t)n;
    return MODEM_HTTPREAD_DATOS;
}

void modem_httpread_iniciar(modem_httpread_t *lector, uint8_t *buf, size_t tam)
{
    memset(lector, 0, sizeof(*lector));
    lector->buf = buf;
    lector->tam = tam;
}

modem_httpread_res_t modem_httpread_alimentar(modem_httpread_t *lector, const uint8_t *datos, size_t n)
{
    modem_httpread_res_t res;

    for (size_t i = 0; i < n; i++)
    {
        if (lector->faltan > 0)
        {
            if (lector->leidos < lector->tam)
            {
                lector->buf[lector->leidos++] = datos[i];
            }
            else
            {
                lector->desbordado = true;
            }
            lector->faltan--;
            continue;
        }

        if (datos[i] != '\n')
        {
            // Lo que no cabe se descarta: ninguna línea que interese llega a MODEM_HTTPREAD_TAM_LINEA
            if (lector->n_linea < sizeof(lector->linea) - 1)
            {
                lector->linea[lector->n_linea++] = (char)datos[i];
            }
            continue;
        }

        if ((lector->n_linea > 0) && (lector->linea[lector->n_linea - 1] == '\r'))
        {
            lector->n_linea--;
        }
        lector->linea[lector->n_linea] = '\0';
        lector->n_linea = 0;

        res = modem_parse_httpread(lector->linea, &lector->faltan);
        if (res == MODEM_HTTPREAD_ERROR)
        {
            return MODEM_HTTPREAD_ERROR;
        }
        if (res == MODEM_HTTPREAD_FIN)
        {
            return lector->desbordado ? MODEM_HTTPREAD_ERROR : MODEM_HTTPREAD_FIN;
        }
    }
    return MODEM_HTTPREAD_SIGUE;
}
