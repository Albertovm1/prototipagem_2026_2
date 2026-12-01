/*******************************************************************************************************/
/**
 *   @file         rfid_manager.c
 *   @addtogroup   RfidManager
 *   @brief        Implementação do gerenciador de etiquetas RFID.
 *   @author       Equipe SmartStock
 *   @details      Valida e processa UIDs recebidos, mantendo a camada RFID isolada da aplicação.
 *
 *   \n <b>Dependencias:</b>
 *   - ESP-IDF Logging.
 *   - RfidManager interface.
 *
 *   \n <b>Observacoes:</b>
 *   - A leitura física do módulo NFC/RFID deve encaminhar o UID para
 *     rfid_manager_process_uid().
 *
 *   Changelog
 *   @version      <b>1.0.0 - 06/11/2026</b> \n Equipe SmartStock \n Documentação inicial do arquivo.
 *
 *   @copyright
 *   @{
 ********************************************************************************************************/

/***********************************************************************************************************************
 * INCLUDES
 **********************************************************************************************************************/
#include <stdio.h>
#include "esp_log.h"
#include "rfid_manager.h"

static const char *TAG = "RFID_MANAGER";

/***********************************************************************************************************************
 * FUNCOES PUBLICAS
 **********************************************************************************************************************/
void rfid_manager_init(void)
{
    ESP_LOGI(TAG, "Gerenciador RFID inicializado.");
}

void rfid_manager_process_uid(const char *uid)
{
    if (uid == NULL || uid[0] == '\0')
    {
        ESP_LOGW(TAG, "UID invalido.");
        return;
    }

    ESP_LOGI(TAG, "Etiqueta identificada!");
    ESP_LOGI(TAG, "UID: %s", uid);

    // Futuramente:
    // 1. Consultar o produto no backend.
    // 2. Verificar a operacao de estoque.
    // 3. Enviar os dados ao servidor.
}

void rfid_manager_simulate_read(void)
{
    // UID ficticio para teste de software.
    const char *uid_teste = "04A1B2C3D4E5F6";

    ESP_LOGI(TAG, "SIMULACAO DE LEITURA RFID");

    rfid_manager_process_uid(uid_teste);
}
