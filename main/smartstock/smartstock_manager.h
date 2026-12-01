/*******************************************************************************************************/
/**
 *   @file         smartstock_manager.h
 *   @addtogroup   SmartStockManager
 *   @brief        Interface de comunicação entre a ESP e o SmartStock.
 *   @author       Equipe SmartStock
 *   @details      Declara o controle da autenticação, do WebSocket e da rota HTTP para o celular.
 *
 *   \n <b>Dependencias:</b>
 *   - ESP-IDF Error Handling.
 *
 *   \n <b>Observacoes:</b>
 *   - A ESP recebe o UID do celular via Wi-Fi e envia a leitura ao backend via WebSocket.
 *
 *   Changelog
 *   @version      <b>1.0.0 - 06/11/2026</b> \n Equipe SmartStock \n Documentação inicial do arquivo.
 *
 *   @copyright
 *   @{
 ********************************************************************************************************/

#ifndef SMARTSTOCK_MANAGER_H
#define SMARTSTOCK_MANAGER_H

#include "esp_err.h"

/** Inicia a comunicação da ESP com o SmartStock. */
esp_err_t smartstock_manager_start(void);

/** Encerra a comunicação da ESP com o SmartStock. */
esp_err_t smartstock_manager_stop(void);

#endif
