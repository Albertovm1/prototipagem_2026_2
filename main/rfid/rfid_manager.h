/*******************************************************************************************************/
/**
 *   @file         rfid_manager.h
 *   @addtogroup   RfidManager
 *   @brief        Interface do gerenciador de etiquetas RFID.
 *   @author       Equipe SmartStock
 *   @details      Declara as funções responsáveis por inicializar e processar UIDs RFID.
 *
 *   \n <b>Dependencias:</b>
 *   - Nenhuma dependência pública específica.
 *
 *   \n <b>Observacoes:</b>
 *   - A integração com o leitor físico deve ser feita neste módulo.
 *
 *   Changelog
 *   @version      <b>1.0.0 - 06/11/2026</b> \n Equipe SmartStock \n Documentação inicial do arquivo.
 *
 *   @copyright
 *   @{
 ********************************************************************************************************/

#ifndef RFID_MANAGER_H
#define RFID_MANAGER_H

/** Inicializa o gerenciador RFID. */
void rfid_manager_init(void);

/** Processa um UID RFID recebido do leitor ou da comunicação externa. */
void rfid_manager_process_uid(const char *uid);

/** Executa uma leitura RFID simulada para testes de software. */
void rfid_manager_simulate_read(void);

#endif
