#ifndef OTA_H
#define OTA_H

/**
 * @brief Confirma o descarta la imagen en ejecución si está pendiente de verificar (primer arranque tras actualizar).
 *
 * Deja en el log la versión en ejecución y el estado OTA de su partición. Con la imagen en
 * ESP_OTA_IMG_PENDING_VERIFY: tx = 200 la marca válida; cualquier otro tx la marca inválida y reinicia con la
 * versión anterior (no vuelve). En cualquier otro estado no hace nada.
 *
 * Llamar después de guardar el ciclo en la SD y antes de cualquier sueño o reinicio: un despertar de deep sleep
 * pasa por el bootloader, que revierte una imagen sin confirmar.
 *
 * @param tx Resultado del envío del ciclo (código HTTP o TX_*).
 */
void ota_confirmar(int tx);

/**
 * @brief Pregunta al servidor si hay una versión nueva; si la hay, la descarga al slot libre y reinicia con ella.
 *
 * Necesita el módem encendido y con datos, y la imagen en ejecución ya confirmada. Solo vuelve si no hay nada
 * que descargar o si algo falla: el motivo queda en el log, la sesión HTTP cerrada y el slot sin activar.
 * La descarga puede bloquear varios minutos.
 */
void ota_actualizar(void);

#endif
