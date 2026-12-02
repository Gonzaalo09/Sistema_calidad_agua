/*
 * Actualización remota del firmware por HTTP a través del módem: confirmación de la imagen nueva y descarga al slot libre.
 * Fuentes: ESP-IDF v6.1, "Over The Air Updates (OTA)" (esp_ota_ops.h, "App Rollback") y esp_app_desc.h;
 * SIM7500_SIM7600 Series AT Command Manual V3.00, 13.2.
 */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_app_desc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_partition.h"
#include "esp_system.h"

#include "modem.h"
#include "ota.h"
#include "ota_decision.h"

// Página provisional 
#define URL_OTA_VERSION "http://gonzaloprueba.alwaysdata.net/ota/version.txt"   // contiene solo el entero de la versión
#define URL_OTA_FIRMWARE "http://gonzaloprueba.alwaysdata.net/ota/firmware.bin" // el .bin de la app, renombrado

#define OTA_TROZO_B 1024               // bytes por AT+HTTPREAD; provisional
#define OTA_TIMEOUT_DESCARGA_MS 600000 // ms de espera de +HTTPACTION del .bin; provisional (estimado en GSM: ~160 s para 600 KB, sin medir)
#define OTA_HTTP_OK 200                // código HTTP exigido en los dos GET
#define OTA_TX_CONFIRMA 200            // tx del ciclo que confirma la imagen nueva: el servidor guardó la medida

// Sin control de flujo: en el ring buffer del UART tiene que caber un trozo entero con sus cabeceras aunque la tarea tarde en leerlo
_Static_assert(MODEM_UART_RX_BUF_SIZE >= 2 * OTA_TROZO_B, "el buffer RX del UART del modem debe ser >= 2 x OTA_TROZO_B");

static const char *TAG = "ota";

// static: fuera de la pila de la tarea. Un solo usuario: tarea_transmision
static uint8_t trozo[OTA_TROZO_B];
static esp_app_desc_t desc_slot;

/** @brief Nombre del estado OTA de una partición, para el log. */
static const char *texto_estado(esp_ota_img_states_t estado)
{
    switch (estado)
    {
    case ESP_OTA_IMG_NEW:
        return "NEW";
    case ESP_OTA_IMG_PENDING_VERIFY:
        return "PENDING_VERIFY";
    case ESP_OTA_IMG_VALID:
        return "VALID";
    case ESP_OTA_IMG_INVALID:
        return "INVALID";
    case ESP_OTA_IMG_ABORTED:
        return "ABORTED";
    default:
        return "UNDEFINED";
    }
}

/** @brief Versión de la imagen grabada en una partición; 0 si particion es NULL, no hay imagen o su versión no es un entero. */
static uint32_t version_de(const esp_partition_t *particion)
{
    uint32_t version = 0;

    if ((particion == NULL) || (esp_ota_get_partition_description(particion, &desc_slot) != ESP_OK))
    {
        return 0;
    }
    ota_parse_version(desc_slot.version, strnlen(desc_slot.version, sizeof(desc_slot.version)), &version);
    return version;
}

/** @brief Lee version.txt del servidor y cierra la sesión HTTP; 0 = sin respuesta o contenido no válido (queda en el log). */
static uint32_t version_servidor(void)
{
    int codigo = 0;
    uint32_t datalen = 0;
    uint32_t version = 0;
    size_t n = 0;

    if ((modem_http_get(URL_OTA_VERSION, MODEM_TIMEOUT_HTTPACTION_MS, &codigo, &datalen) != MODEM_OK) || (codigo != OTA_HTTP_OK))
    {
        ESP_LOGW(TAG, "version.txt: sin respuesta 200 del servidor (codigo %d)", codigo);
    }
    // n != datalen: el archivo no cabe en un trozo, así que no es solo un entero
    // Lo escribe por dentro, si no hay parse sale el log 
    else if ((modem_http_leer(0, trozo, sizeof(trozo), &n) != MODEM_OK) || (n != datalen) ||
             !ota_parse_version((const char *)trozo, n, &version))
    {
        ESP_LOGW(TAG, "version.txt no valido (%lu B): se trata como si no hubiera version nueva", (unsigned long)datalen);
    }

    modem_http_terminar();
    return version;
}

/**
 * @brief Descarga el firmware al slot libre, lo verifica y reinicia con él. Solo vuelve si algo falla.
 *
 * En cualquier fallo deja el paso en el log, libera la actualización a medias y cierra la sesión HTTP; el slot
 * de arranque no cambia.
 */
static void descargar(uint32_t version)
{
    const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
    esp_ota_handle_t ota = 0;
    bool iniciada = false; // se llamó a esp_ota_begin y no a esp_ota_end
    const char *paso = "GET";
    int codigo = 0;
    uint32_t datalen = 0;
    uint32_t escritos = 0;
    size_t n = 0;
    uint32_t t0 = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
    bool ok;

    ESP_LOGI(TAG, "descarga de la version %lu: inicio", (unsigned long)version);

    // Pide el binario al servidor y comprueba que la respuesta sirve
    // Primero, slot: si hay espacio libre, GET del nuevo .bin == OK, codigo == 200(respondio OK), que no está vacío y que hay espacio
    ok = (slot != NULL) &&
         (modem_http_get(URL_OTA_FIRMWARE, OTA_TIMEOUT_DESCARGA_MS, &codigo, &datalen) == MODEM_OK) &&
         (codigo == OTA_HTTP_OK) && (datalen > 0) && (datalen <= slot->size);
    ESP_LOGI(TAG, "+HTTPACTION a los %lu ms: codigo %d, datalen %lu B", (unsigned long)((uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS) - t0),
             codigo, (unsigned long)datalen);

    if (ok)
    {
        paso = "esp_ota_begin";
        iniciada = true; // también si falla: si el fallo es al borrar el slot, el handle ya está reservado
        // Primero borras el espacio que vas a escribir
        ok = (esp_ota_begin(slot, datalen, &ota) == ESP_OK);
    }
    while (ok && (escritos < datalen))
    {
        paso = "HTTPREAD";
        // n == 0 con datos pendientes: el módulo no los tiene, y sin este corte el bucle no terminaría
        // leer pide 1024B por eso hay que hacer un bucle 
        ok = (modem_http_leer(escritos, trozo, sizeof(trozo), &n) == MODEM_OK) && (n > 0) && (n <= datalen - escritos);
        if (ok)
        {
            paso = "esp_ota_write";
            ok = (esp_ota_write(ota, trozo, n) == ESP_OK);
            escritos += (uint32_t)n;
        }
    }
    if (ok)
    {
        paso = "esp_ota_end";
        iniciada = false; // esp_ota_end libera el handle también cuando falla la verificación
        ok = (esp_ota_end(ota) == ESP_OK);
    }
    if (ok)
    {
        paso = "version de la imagen";
        ok = (version_de(slot) == version);
    }
    if (ok)
    {
        paso = "esp_ota_set_boot_partition";
        ok = (esp_ota_set_boot_partition(slot) == ESP_OK);
    }

    if (iniciada)
    {
        esp_ota_abort(ota);
    }
    modem_http_terminar();

    // La pila se mide aquí porque, si todo va bien, el reinicio llega antes que el log de pila del ciclo
    ESP_LOGI(TAG, "descarga: %lu de %lu B escritos en %lu ms; pila libre minima %u B", (unsigned long)escritos, (unsigned long)datalen,
             (unsigned long)((uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS) - t0), (unsigned)uxTaskGetStackHighWaterMark(NULL));
    if (!ok)
    {
        ESP_LOGE(TAG, "actualizacion fallida en el paso: %s. Se reintenta en el ciclo siguiente", paso);
        return;
    }

    // Reinicio y no deep sleep: la versión nueva hace un ciclo inmediato, y su POST la confirma o la revierte
    ESP_LOGI(TAG, "version %lu grabada en %s: reinicio", (unsigned long)version, slot->label);
    esp_restart();
}

// ----------------------------------------------------API_PUBLICA---------------------------------------------------------

void ota_confirmar(int tx)
{
    const esp_partition_t *particion = esp_ota_get_running_partition();
    esp_ota_img_states_t estado = ESP_OTA_IMG_UNDEFINED;
    esp_err_t err = esp_ota_get_state_partition(particion, &estado);

    if (err != ESP_OK)
    {
        ESP_LOGW(TAG, "version %s: estado OTA ilegible (%s)", esp_app_get_description()->version, esp_err_to_name(err));
        return;
    }
    ESP_LOGI(TAG, "version %s en %s, estado OTA %s", esp_app_get_description()->version, particion->label, texto_estado(estado));

    if (estado != ESP_OTA_IMG_PENDING_VERIFY)
    {
        return;
    }

    if (tx == OTA_TX_CONFIRMA)
    {
        err = esp_ota_mark_app_valid_cancel_rollback();
        if (err == ESP_OK)
        {
            ESP_LOGI(TAG, "tx %d: version confirmada", tx);
        }
        else
        {
            ESP_LOGE(TAG, "tx %d, pero no se pudo confirmar la version (%s): se revertira en el proximo arranque", tx, esp_err_to_name(err));
        }
        return;
    }

    ESP_LOGE(TAG, "tx %d: version descartada, se vuelve a la anterior", tx);
    err = esp_ota_mark_app_invalid_rollback_and_reboot(); // si puede revertir, reinicia y no vuelve
    ESP_LOGE(TAG, "rollback imposible (%s)", esp_err_to_name(err));
}

void ota_actualizar(void)
{
    const esp_app_desc_t *app = esp_app_get_description();
    uint32_t actual = 0;
    uint32_t servidor;
    uint32_t invalida;

    if (!ota_parse_version(app->version, strnlen(app->version, sizeof(app->version)), &actual))
    {
        ESP_LOGE(TAG, "la version en ejecucion (%s) no es un entero: no se comprueba el servidor", app->version);
        return;
    }

    servidor = version_servidor();
    if (servidor == 0)
    {
        return;
    }

    invalida = version_de(esp_ota_get_last_invalid_partition());
    if (!ota_hay_que_descargar(servidor, actual, invalida))
    {
        ESP_LOGI(TAG, "servidor %lu, en ejecucion %lu, ultima invalida %lu: no se descarga", (unsigned long)servidor,
                 (unsigned long)actual, (unsigned long)invalida);
        return;
    }

    ESP_LOGI(TAG, "servidor %lu, en ejecucion %lu, ultima invalida %lu: se descarga", (unsigned long)servidor,
             (unsigned long)actual, (unsigned long)invalida);
    descargar(servidor);
}
