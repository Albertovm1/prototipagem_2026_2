
/*******************************************************************************************************/
/**
 *   @file         wifi_manager.h
 *   @addtogroup   WifiManager
 *   @brief        Interface de gerenciamento da conexão Wi-Fi.
 *   @author       Equipe SmartStock
 *   @details      Declara as funções de inicialização, estado e sincronização da rede Wi-Fi.
 *
 *   \n <b>Dependencias:</b>
 *   - ESP-IDF Wi-Fi.
 *   - FreeRTOS Event Groups.
 *
 *   \n <b>Observacoes:</b>
 *   - As credenciais são fornecidas pelas opções CONFIG_WIFI_SSID e CONFIG_WIFI_PASSWORD.
 *
 *   Changelog
 *   @version      <b>1.0.0 - 06/11/2026</b> \n Equipe SmartStock \n Documentação inicial do arquivo.
 *
 *   @copyright
 *   @{
 ********************************************************************************************************/

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

/** Inicializa o driver Wi-Fi no modo estação. */
esp_err_t wifi_manager_init(void);

/** Retorna true quando a ESP possui endereço IP na rede. */
bool wifi_manager_is_connected(void);

/** Aguarda a conexão Wi-Fi pelo tempo informado em milissegundos. */
bool wifi_manager_wait_for_connection(uint32_t timeout_ms);

#endif
