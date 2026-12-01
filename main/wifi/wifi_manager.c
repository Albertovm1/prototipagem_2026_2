
/*******************************************************************************************************/
/**
 *   @file         wifi_manager.c
 *   @addtogroup   WifiManager
 *   @brief        Implementação do gerenciamento da conexão Wi-Fi.
 *   @author       Equipe SmartStock
 *   @details      Inicializa a NVS, a interface STA e trata os eventos de conexão da ESP.
 *
 *   \n <b>Dependencias:</b>
 *   - ESP-IDF Wi-Fi, eventos e rede.
 *   - FreeRTOS Event Groups.
 *   - NVS Flash.
 *
 *   \n <b>Observacoes:</b>
 *   - O módulo tenta reconectar automaticamente quando a rede é perdida.
 *   - O endereço IP obtido é exibido no monitor serial.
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
#include "wifi_manager.h"

#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"

#define WIFI_CONNECTED_BIT BIT0

static const char *TAG = "WIFI_MANAGER";

static EventGroupHandle_t wifi_event_group;

static esp_netif_t *wifi_netif = NULL;

/***********************************************************************************************************************
 * FUNCOES PRIVADAS
 **********************************************************************************************************************/
// --------------------------------------------------
// Inicializacao da NVS
// --------------------------------------------------

static esp_err_t wifi_nvs_init(void)
{
    esp_err_t ret = nvs_flash_init();

    if (ret == ESP_ERR_NVS_NO_FREE_PAGES ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        ESP_LOGW(TAG, "NVS precisa ser reinicializada.");

        ret = nvs_flash_erase();

        if (ret != ESP_OK) {
            return ret;
        }

        ret = nvs_flash_init();
    }

    return ret;
}

// --------------------------------------------------
// Tratamento dos eventos Wi-Fi
// --------------------------------------------------

static void wifi_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data)
{
    if (event_base == WIFI_EVENT &&
        event_id == WIFI_EVENT_STA_START)
    {
        ESP_LOGI(TAG, "Wi-Fi iniciado. Tentando conectar...");

        esp_wifi_connect();
    }

    else if (event_base == WIFI_EVENT &&
             event_id == WIFI_EVENT_STA_DISCONNECTED)
    {
        xEventGroupClearBits(wifi_event_group,
                             WIFI_CONNECTED_BIT);

        ESP_LOGW(TAG, "Wi-Fi desconectado. Tentando novamente...");

        esp_wifi_connect();
    }

    else if (event_base == IP_EVENT &&
             event_id == IP_EVENT_STA_GOT_IP)
    {
        ip_event_got_ip_t *event =
            (ip_event_got_ip_t *)event_data;

        ESP_LOGI(TAG, "Conectado ao Wi-Fi!");
        ESP_LOGI(TAG, "Endereco IP: " IPSTR,
                 IP2STR(&event->ip_info.ip));

        xEventGroupSetBits(wifi_event_group,
                           WIFI_CONNECTED_BIT);
    }
}

// --------------------------------------------------
// Inicializacao do gerenciador Wi-Fi
// --------------------------------------------------

esp_err_t wifi_manager_init(void)
{
    esp_err_t ret;

    if (wifi_event_group != NULL) {
        ESP_LOGW(TAG, "Wi-Fi ja foi inicializado.");
        return ESP_OK;
    }

    if (strlen(CONFIG_WIFI_SSID) == 0) {
        ESP_LOGE(TAG, "SSID nao configurado!");
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Inicializando gerenciador Wi-Fi...");

    // 1. Inicializa NVS
    ret = wifi_nvs_init();

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro ao inicializar NVS: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    // 2. Inicializa interface de rede
    ret = esp_netif_init();

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro ao inicializar netif: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    // 3. Cria event loop
    ret = esp_event_loop_create_default();

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro ao criar event loop: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    // 4. Cria interface Wi-Fi STA
    wifi_netif = esp_netif_create_default_wifi_sta();

    if (wifi_netif == NULL) {
        ESP_LOGE(TAG, "Erro ao criar interface STA");
        return ESP_FAIL;
    }

    // 5. Cria grupo de eventos
    wifi_event_group = xEventGroupCreate();

    if (wifi_event_group == NULL) {
        ESP_LOGE(TAG, "Erro ao criar grupo de eventos");
        return ESP_ERR_NO_MEM;
    }

    // 6. Inicializa driver Wi-Fi
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();

    ret = esp_wifi_init(&cfg);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro ao inicializar Wi-Fi: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    // 7. Registra eventos
    ret = esp_event_handler_register(
        WIFI_EVENT,
        ESP_EVENT_ANY_ID,
        &wifi_event_handler,
        NULL
    );

    if (ret != ESP_OK) {
        return ret;
    }

    ret = esp_event_handler_register(
        IP_EVENT,
        IP_EVENT_STA_GOT_IP,
        &wifi_event_handler,
        NULL
    );

    if (ret != ESP_OK) {
        return ret;
    }

    // 8. Configura rede Wi-Fi
    wifi_config_t wifi_config = {0};

    strncpy(
        (char *)wifi_config.sta.ssid,
        CONFIG_WIFI_SSID,
        sizeof(wifi_config.sta.ssid) - 1
    );

    strncpy(
        (char *)wifi_config.sta.password,
        CONFIG_WIFI_PASSWORD,
        sizeof(wifi_config.sta.password) - 1
    );

    ret = esp_wifi_set_mode(WIFI_MODE_STA);

    if (ret != ESP_OK) {
        return ret;
    }

    /*
     * O ESP32-C6 habilita 802.11ax por padrao em redes 2.4 GHz.
     * Algumas redes/roteadores causam falha durante a associacao nesse modo.
     * Mantemos apenas 802.11b/g/n para melhorar a compatibilidade.
     */
    ret = esp_wifi_set_protocol(
        WIFI_IF_STA,
        WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N
    );

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro ao configurar protocolo Wi-Fi: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    ret = esp_wifi_set_config(
        WIFI_IF_STA,
        &wifi_config
    );

    if (ret != ESP_OK) {
        return ret;
    }

    // 9. Inicia Wi-Fi
    ret = esp_wifi_start();

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Erro ao iniciar Wi-Fi: %s",
                 esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Gerenciador Wi-Fi iniciado!");

    return ESP_OK;
}

// --------------------------------------------------
// Verifica conexão
// --------------------------------------------------

bool wifi_manager_is_connected(void)
{
    if (wifi_event_group == NULL) {
        return false;
    }

    EventBits_t bits = xEventGroupGetBits(wifi_event_group);

    return (bits & WIFI_CONNECTED_BIT) != 0;
}

// --------------------------------------------------
// Aguarda conexao
// --------------------------------------------------

bool wifi_manager_wait_for_connection(uint32_t timeout_ms)
{
    if (wifi_event_group == NULL) {
        return false;
    }

    EventBits_t bits = xEventGroupWaitBits(
        wifi_event_group,
        WIFI_CONNECTED_BIT,
        pdFALSE,
        pdTRUE,
        pdMS_TO_TICKS(timeout_ms)
    );

    return (bits & WIFI_CONNECTED_BIT) != 0;
}
