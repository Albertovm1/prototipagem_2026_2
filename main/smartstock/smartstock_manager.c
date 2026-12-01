/*******************************************************************************************************/
/**
 *   @file         smartstock_manager.c
 *   @addtogroup   SmartStockManager
 *   @brief        Comunicação entre a ESP, o celular e o backend SmartStock.
 *   @author       Equipe SmartStock
 *   @details      Autentica a ESP no backend, mantém o WebSocket e disponibiliza
 *                 POST /rfid para receber UIDs enviados pelo celular via Wi-Fi.
 *
 *   \n <b>Dependencias:</b>
 *   - ESP-IDF HTTP Client.
 *   - ESP-IDF HTTP Server.
 *   - ESP WebSocket Client.
 *   - cJSON.
 *   - WifiManager.
 *   - RfidManager.
 *
 *   \n <b>Observacoes:</b>
 *   - O SmartStock deve solicitar uma leitura antes do celular enviar o UID.
 *   - O UID recebido pelo celular é encaminhado ao backend com o leituraId pendente.
 *
 *   Changelog
 *   @version      <b>1.0.0 - 06/11/2026</b> \n Equipe SmartStock \n Comunicação Wi-Fi com celular e backend.
 *
 *   @copyright
 *   @{
 ********************************************************************************************************/

/***********************************************************************************************************************
 * INCLUDES
 **********************************************************************************************************************/
#include "smartstock_manager.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "cJSON.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_websocket_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "rfid/rfid_manager.h"
#include "wifi/wifi_manager.h"

static const char *TAG = "SMARTSTOCK";

#define AUTH_TIMEOUT_MS 5000
#define CONNECT_RETRY_MS 5000
#define JSON_BUFFER_SIZE 256

static esp_websocket_client_handle_t websocket_client;
static TaskHandle_t connection_task;
static bool manager_running;
static httpd_handle_t http_server;
static char pending_reading_id[64];
static bool websocket_connected;

/***********************************************************************************************************************
 * TIPOS PRIVADOS
 **********************************************************************************************************************/
typedef struct {
    char data[JSON_BUFFER_SIZE];
    size_t length;
} auth_response_t;

/***********************************************************************************************************************
 * FUNCOES PRIVADAS
 **********************************************************************************************************************/
static esp_err_t auth_http_event_handler(esp_http_client_event_t *event)
{
    auth_response_t *response = event->user_data;

    if (event->event_id == HTTP_EVENT_ON_DATA &&
        response != NULL &&
        event->data != NULL &&
        response->length < sizeof(response->data) - 1) {
        size_t remaining = sizeof(response->data) - 1 - response->length;
        size_t copy_length = event->data_len < remaining ?
                             (size_t)event->data_len : remaining;
        memcpy(response->data + response->length, event->data, copy_length);
        response->length += copy_length;
        response->data[response->length] = '\0';
    }

    return ESP_OK;
}

static esp_err_t authenticate_device(void)
{
    char payload[128];
    int payload_length = snprintf(
        payload,
        sizeof(payload),
        "{\"chavePublica\":\"%s\"}",
        CONFIG_SMARTSTOCK_DEVICE_KEY
    );

    if (payload_length < 0 || (size_t)payload_length >= sizeof(payload)) {
        return ESP_ERR_INVALID_SIZE;
    }

    auth_response_t response = {0};
    esp_http_client_config_t config = {
        .url = CONFIG_SMARTSTOCK_API_BASE_URL "/embarcado/auth",
        .method = HTTP_METHOD_POST,
        .timeout_ms = AUTH_TIMEOUT_MS,
        .event_handler = auth_http_event_handler,
        .user_data = &response,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        return ESP_ERR_NO_MEM;
    }

    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, payload, payload_length);

    esp_err_t err = esp_http_client_perform(client);
    int status_code = esp_http_client_get_status_code(client);

    if (err == ESP_OK && status_code == 200) {
        ESP_LOGI(TAG, "Dispositivo autenticado no SmartStock.");
    } else if (err == ESP_OK) {
        ESP_LOGE(TAG, "Falha na autenticacao: HTTP %d - %s",
                 status_code, response.data);
        err = ESP_FAIL;
    } else {
        ESP_LOGE(TAG, "Erro na autenticacao: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return err;
}

static esp_err_t send_registration(void)
{
    const char *registration =
        "{\"tipo\":\"REGISTRO\",\"chavePublica\":\"";
    char message[JSON_BUFFER_SIZE];
    int length = snprintf(
        message,
        sizeof(message),
        "%s%s\"}",
        registration,
        CONFIG_SMARTSTOCK_DEVICE_KEY
    );

    if (length < 0 || (size_t)length >= sizeof(message)) {
        return ESP_ERR_INVALID_SIZE;
    }

    int sent = esp_websocket_client_send_text(websocket_client, message, length,
                                              pdMS_TO_TICKS(AUTH_TIMEOUT_MS));
    return sent == length ? ESP_OK : ESP_FAIL;
}

static esp_err_t send_rfid_response(const char *leitura_id, const char *uid)
{
    char message[JSON_BUFFER_SIZE];

    int length = snprintf(
        message,
        sizeof(message),
        "{\"tipo\":\"RFID_LIDO\",\"leituraId\":\"%s\","
        "\"codigoRfid\":\"%s\"}",
        leitura_id,
        uid
    );

    if (length < 0 || (size_t)length >= sizeof(message)) {
        ESP_LOGE(TAG, "Mensagem RFID excedeu o buffer.");
        return ESP_ERR_INVALID_SIZE;
    }

    rfid_manager_process_uid(uid);
    int sent = esp_websocket_client_send_text(websocket_client, message, length,
                                              pdMS_TO_TICKS(AUTH_TIMEOUT_MS));
    if (sent != length) {
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Leitura RFID enviada: %s", uid);
    return ESP_OK;
}

static esp_err_t phone_rfid_handler(httpd_req_t *request)
{
    char body[JSON_BUFFER_SIZE] = {0};
    int received = httpd_req_recv(request, body, sizeof(body) - 1);
    if (received <= 0) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "JSON ausente");
        return ESP_FAIL;
    }
    body[received] = '\0';

    cJSON *root = cJSON_Parse(body);
    cJSON *uid_item = root != NULL ? cJSON_GetObjectItem(root, "uid") : NULL;
    if (!cJSON_IsString(uid_item) || uid_item->valuestring[0] == '\0') {
        cJSON_Delete(root);
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST,
                            "Informe {\\\"uid\\\":\\\"...\\\"}");
        return ESP_FAIL;
    }

    if (pending_reading_id[0] == '\0' || websocket_client == NULL ||
        !websocket_connected) {
        cJSON_Delete(root);
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST,
                            "Nenhuma leitura RFID aguardando");
        return ESP_FAIL;
    }

    esp_err_t result = send_rfid_response(pending_reading_id, uid_item->valuestring);
    cJSON_Delete(root);
    if (result != ESP_OK) {
        httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST,
                            "Nao foi possivel enviar ao SmartStock");
        return result;
    }

    pending_reading_id[0] = '\0';
    httpd_resp_set_type(request, "application/json");
    httpd_resp_sendstr(request, "{\"ok\":true}");
    return ESP_OK;
}

static esp_err_t start_phone_http_server(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    if (httpd_start(&http_server, &config) != ESP_OK) {
        return ESP_FAIL;
    }

    httpd_uri_t uri = {
        .uri = "/rfid",
        .method = HTTP_POST,
        .handler = phone_rfid_handler,
        .user_ctx = NULL,
    };
    return httpd_register_uri_handler(http_server, &uri);
}

static void websocket_event_handler(void *handler_args,
                                    esp_event_base_t base,
                                    int32_t event_id,
                                    void *event_data)
{
    esp_websocket_event_data_t *event = event_data;
    (void)handler_args;
    (void)base;

    switch (event_id) {
    case WEBSOCKET_EVENT_CONNECTED:
        websocket_connected = true;
        ESP_LOGI(TAG, "WebSocket conectado.");
        if (send_registration() != ESP_OK) {
            ESP_LOGE(TAG, "Nao foi possivel registrar o dispositivo.");
        }
        break;

    case WEBSOCKET_EVENT_DATA:
        if (event->op_code != WS_TRANSPORT_OPCODES_TEXT ||
            event->data_ptr == NULL || event->data_len <= 0) {
            break;
        }

        char json_buffer[JSON_BUFFER_SIZE];
        size_t copy_length = event->data_len < sizeof(json_buffer) - 1 ?
                             (size_t)event->data_len : sizeof(json_buffer) - 1;
        memcpy(json_buffer, event->data_ptr, copy_length);
        json_buffer[copy_length] = '\0';

        cJSON *root = cJSON_Parse(json_buffer);
        if (root == NULL) {
            ESP_LOGW(TAG, "Mensagem WebSocket invalida: %s", json_buffer);
            break;
        }

        cJSON *type = cJSON_GetObjectItemCaseSensitive(root, "tipo");
        if (cJSON_IsString(type) && strcmp(type->valuestring, "REGISTRO_CONFIRMADO") == 0) {
            ESP_LOGI(TAG, "Registro do dispositivo confirmado.");
        } else if (cJSON_IsString(type) && strcmp(type->valuestring, "SOLICITAR_LEITURA") == 0) {
            cJSON *reading_id = cJSON_GetObjectItemCaseSensitive(root, "leituraId");
            if (cJSON_IsString(reading_id) && reading_id->valuestring[0] != '\0') {
                ESP_LOGI(TAG, "Solicitacao de leitura recebida: %s", reading_id->valuestring);
                snprintf(pending_reading_id, sizeof(pending_reading_id), "%s",
                         reading_id->valuestring);
            } else {
                ESP_LOGW(TAG, "Solicitacao sem leituraId.");
            }
        }
        cJSON_Delete(root);
        break;

    case WEBSOCKET_EVENT_DISCONNECTED:
        websocket_connected = false;
        ESP_LOGW(TAG, "WebSocket desconectado; reconexao automatica ativa.");
        break;

    case WEBSOCKET_EVENT_ERROR:
        ESP_LOGE(TAG, "Erro no WebSocket.");
        break;

    default:
        break;
    }
}

static void connection_task_function(void *arg)
{
    (void)arg;

    while (manager_running) {
        if (!wifi_manager_wait_for_connection(CONNECT_RETRY_MS)) {
            continue;
        }

        if (authenticate_device() != ESP_OK) {
            vTaskDelay(pdMS_TO_TICKS(CONNECT_RETRY_MS));
            continue;
        }

        esp_websocket_client_config_t config = {
            .uri = CONFIG_SMARTSTOCK_WS_URL,
            .disable_auto_reconnect = false,
            .reconnect_timeout_ms = CONNECT_RETRY_MS,
        };

        websocket_client = esp_websocket_client_init(&config);
        if (websocket_client == NULL) {
            ESP_LOGE(TAG, "Nao foi possivel criar o cliente WebSocket.");
            vTaskDelay(pdMS_TO_TICKS(CONNECT_RETRY_MS));
            continue;
        }

        esp_websocket_register_events(websocket_client, WEBSOCKET_EVENT_ANY,
                                      websocket_event_handler, NULL);
        esp_err_t err = esp_websocket_client_start(websocket_client);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Nao foi possivel iniciar o WebSocket: %s",
                     esp_err_to_name(err));
            esp_websocket_client_destroy(websocket_client);
            websocket_client = NULL;
            vTaskDelay(pdMS_TO_TICKS(CONNECT_RETRY_MS));
            continue;
        }

        while (manager_running && wifi_manager_is_connected()) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }

        if (websocket_client != NULL) {
            websocket_connected = false;
            esp_websocket_client_stop(websocket_client);
            esp_websocket_client_destroy(websocket_client);
            websocket_client = NULL;
        }
    }

    connection_task = NULL;
    vTaskDelete(NULL);
}

esp_err_t smartstock_manager_start(void)
{
    if (manager_running) {
        return ESP_OK;
    }

    if (CONFIG_SMARTSTOCK_DEVICE_KEY[0] == '\0') {
        ESP_LOGE(TAG, "Configure SMARTSTOCK_DEVICE_KEY no menuconfig.");
        return ESP_ERR_INVALID_ARG;
    }

    manager_running = true;
    if (start_phone_http_server() != ESP_OK) {
        ESP_LOGE(TAG, "Nao foi possivel iniciar HTTP para leitura pelo celular.");
        manager_running = false;
        return ESP_FAIL;
    }
    BaseType_t created = xTaskCreate(
        connection_task_function,
        "smartstock_connection",
        6144,
        NULL,
        5,
        &connection_task
    );

    if (created != pdPASS) {
        manager_running = false;
        return ESP_ERR_NO_MEM;
    }

    return ESP_OK;
}

esp_err_t smartstock_manager_stop(void)
{
    manager_running = false;
    if (websocket_client != NULL) {
        esp_websocket_client_stop(websocket_client);
    }
    return ESP_OK;
}
