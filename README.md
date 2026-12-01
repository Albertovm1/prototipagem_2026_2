# Auto Minimercado RFID

Sistema integrado para um minimercado autônomo, com identificação de produtos por RFID, operação de venda sem atendente e cadastro de etiquetas por meio de um ESP32.

O projeto reúne firmware, API, interface web, banco de dados e ferramentas de teste em um único repositório.

## Visão geral

```text
┌────────────────────┐       Wi-Fi / HTTP / WebSocket       ┌─────────────────────┐
│ ESP32-C6 + RFID    │ ───────────────────────────────────▶ │ SmartStock Backend  │
│ Venda / Cadastro   │                                      │ Spring Boot + Java  │
└────────────────────┘                                      └──────────┬──────────┘
                                                                        │ PostgreSQL / REST
                                                                        ▼
                                                              ┌─────────────────────┐
                                                              │ SmartStock Frontend │
                                                              │ React + TypeScript  │
                                                              └─────────────────────┘
```

### Fluxo principal

1. O usuário solicita uma leitura de venda ou cadastro pela interface web.
2. O backend envia a solicitação ao ESP32 pelo WebSocket.
3. O leitor RFID conectado ao ESP32 identifica a etiqueta.
4. O ESP32 envia o UID da etiqueta ao backend.
5. O backend identifica o produto ou vincula a tag ao cadastro.
6. A interface web atualiza o estado da operação.

## Componentes

| Componente | Localização | Tecnologia |
|---|---|---|
| Firmware | `main/` | ESP-IDF, C, ESP32-C6 |
| Backend | `smartstock/smart/` | Spring Boot, Java 25, Gradle |
| Frontend | `smartstock/smart-frontend/` | React, TypeScript, Vite |
| Banco de dados | `smartstock/smart/compose.yaml` | PostgreSQL |
| Simulador | `smartstock/simula-embarcado.py` | Python, WebSocket |

## Requisitos

- Git
- Docker Desktop
- Java 25
- Node.js 20+ ou Bun
- Python 3.8+ (opcional, apenas para o simulador)
- ESP-IDF 5.5+ e extensão ESP-IDF para VS Code
- ESP32-C6 e leitor RFID compatível

## Execução rápida

### 1. Banco de dados

```powershell
cd smartstock/smart
docker compose up -d
```

### 2. Configuração do backend

Crie a configuração local a partir do exemplo:

```powershell
Copy-Item src/main/resources/application.properties.example src/main/resources/application.properties
```

O backend também precisa de um par de chaves RSA para assinar os tokens JWT. Com o OpenSSL instalado:

```powershell
cd src/main/resources
openssl genpkey -algorithm RSA -out app.key -pkeyopt rsa_keygen_bits:2048
openssl pkey -in app.key -pubout -out app.pub
cd ../../..
```

As chaves e o `application.properties` real são arquivos locais e não devem ser enviados ao Git.

### 3. Iniciar a API

No diretório `smartstock/smart/`:

```powershell
.\gradlew.bat bootRun --args='--server.address=0.0.0.0'
```

URLs principais:

- API: `http://localhost:8080`
- Health check: `http://localhost:8080/health`
- Swagger: `http://localhost:8080/swagger-ui.html`
- WebSocket: `ws://localhost:8080/ws/embarcado`

O endereço `0.0.0.0` é necessário quando o ESP32 acessa a API pela rede local.

### 4. Iniciar o frontend

Em outro terminal:

```powershell
cd smartstock/smart-frontend
npm install
npm run dev
```

A aplicação web ficará disponível em `http://localhost:5173`.

Comandos úteis:

```powershell
npm run build   # valida o TypeScript e gera o build de produção
npm run lint    # executa o Biome
npm run preview # serve o build de produção localmente
```

## Firmware ESP32-C6

O firmware está na raiz do repositório e utiliza o CMake do ESP-IDF.

### Configuração de rede

O arquivo `sdkconfig` contém configurações locais e é ignorado pelo Git. Use `sdkconfig.defaults` como referência e configure:

```text
CONFIG_WIFI_SSID="NOME_DA_REDE"
CONFIG_WIFI_PASSWORD="SENHA_DA_REDE"
CONFIG_SMARTSTOCK_API_BASE_URL="http://IP_DO_COMPUTADOR:8080/v1"
CONFIG_SMARTSTOCK_WS_URL="ws://IP_DO_COMPUTADOR:8080/ws/embarcado"
CONFIG_SMARTSTOCK_DEVICE_KEY="CHAVE_PUBLICA_DO_EMBARCADO"
```

Não use `localhost` nas URLs do ESP32. Para o dispositivo, `localhost` aponta para o próprio ESP32; use o IP do computador na mesma rede Wi-Fi.

No VS Code, use a extensão ESP-IDF:

1. `ESP-IDF: Set Espressif Device Target` → `esp32c6`
2. `ESP-IDF: Build your project`
3. `ESP-IDF: Flash your project`
4. `ESP-IDF: Monitor your device`

Pela linha de comando, a porta utilizada neste projeto é normalmente `COM4`:

```powershell
idf.py -p COM4 build
idf.py -p COM4 flash monitor
```

Se a porta estiver ocupada, feche outros monitores seriais ou terminais que estejam usando a mesma COM.

## Cadastro e venda

O sistema possui dois tipos de embarcado:

- **VENDA / Leitura:** lê as etiquetas dos produtos e participa do fluxo de compra.
- **CADASTRO / Escrita:** usado para solicitar uma leitura e vincular uma tag RFID a um produto.

```text
Frontend → Backend → WebSocket → ESP32 → Leitor RFID
                                      │
                                      └── UID → Backend → Produto
```

O celular pode ser usado como leitor NFC em testes, mas o fluxo oficial utiliza o leitor RFID conectado ao ESP32.

## Simulador de embarcado

Para testar a integração sem o hardware:

```powershell
cd smartstock
python -m pip install requests websockets
python simula-embarcado.py --all
```

Também é possível iniciar um dispositivo específico:

```powershell
python simula-embarcado.py --chave-publica <UUID> --tipo VENDA
```

O UUID precisa existir no cadastro de embarcados do backend.

## Usuário inicial de desenvolvimento

O Liquibase cria um usuário administrativo para o ambiente de desenvolvimento:

```text
E-mail: joao@email.com
Senha: 123456
```

Altere essas credenciais antes de utilizar o sistema em um ambiente real.

## Estrutura do repositório

```text
minimercado_rfid/
├── main/                    # Firmware ESP32-C6
│   ├── rfid/                # Gerenciamento do leitor RFID
│   ├── smartstock/          # Comunicação com o backend
│   └── wifi/                # Gerenciamento da conexão Wi-Fi
├── smartstock/
│   ├── smart/               # API Spring Boot e PostgreSQL
│   ├── smart-frontend/      # Aplicação web React
│   └── simula-embarcado.py  # Simulador de ESP32
├── Docs/                    # Diagramas e documentação visual
├── partitions.csv           # Tabela de partições do ESP32
├── sdkconfig.defaults       # Modelo de configuração do firmware
└── CMakeLists.txt           # Projeto ESP-IDF
```

## Segurança e versionamento

Não publique no repositório:

- `sdkconfig` com SSID e senha do Wi-Fi;
- `application.properties` com credenciais reais;
- `app.key`, `app.pub` ou qualquer chave privada;
- tokens, senhas, certificados e arquivos `.env`;
- pastas `build/`, `node_modules/` e logs.

Antes de abrir um pull request, confirme que nenhum segredo apareceu no diff:

```powershell
git status
git diff --cached
```

## Status do projeto

O protótipo contempla:

- comunicação Wi-Fi entre ESP32-C6 e backend;
- autenticação de embarcado;
- comunicação WebSocket;
- cadastro e leitura de tags RFID;
- gerenciamento de produtos, lojas e vendas;
- interface web para operação do minimercado;
- simulador para testes sem hardware.

## Licença

Este projeto ainda não possui uma licença de código aberto definida. Consulte o responsável pelo repositório antes de reutilizar ou redistribuir o código.

