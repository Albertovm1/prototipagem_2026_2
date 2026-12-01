
/*******************************************************************************************************/
/**
 *   @file         main.c
 *   @addtogroup   Main
 *   @brief        Ponto de entrada da aplicação Minimercado RFID.
 *   @author       Equipe SmartStock
 *   @details      Inicializa os módulos de Wi-Fi, RFID e comunicação com o SmartStock.
 *
 *   \n <b>Dependencias:</b>
 *   - FreeRTOS.
 *   - WiFiManager.
 *   - RfidManager.
 *   - SmartStockManager.
 *
 *   \n <b>Observacoes:</b>
 *   - A inicialização dos módulos deve ocorrer antes do loop principal.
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

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "esp_err.h"

#include "wifi/wifi_manager.h"
#include "rfid/rfid_manager.h"
#include "smartstock/smartstock_manager.h"

static const char *TAG = "MINIMERCADO";

/***********************************************************************************************************************
 * FUNCOES PUBLICAS
 **********************************************************************************************************************/
void app_main(void)
{
    ESP_LOGI(TAG, "================================");
    ESP_LOGI(TAG, "       MINIMERCADO RFID");
    ESP_LOGI(TAG, "================================");

    // 1. Inicializa o Wi-Fi
    ESP_LOGI(TAG, "Inicializando Wi-Fi...");

    ESP_ERROR_CHECK(wifi_manager_init());

    // 2. Inicializa o RFID
    ESP_LOGI(TAG, "Inicializando modulo RFID...");
    
    rfid_manager_init();

    // 3. Conecta ao backend SmartStock quando o Wi-Fi estiver disponível
    ESP_ERROR_CHECK(smartstock_manager_start());

    ESP_LOGI(TAG, "Inicializacao concluida!");

    // 4. Loop principal
    while (1)
    {
        if (wifi_manager_is_connected())
        {
            ESP_LOGI(TAG, "Wi-Fi conectado!");
        }
        else
        {
            ESP_LOGW(TAG, "Aguardando conexao Wi-Fi...");
        }

        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}
