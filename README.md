# SMF — Nó Sensor de Baixo Consumo com Zephyr SMF e OpenThread

<!-- README completo para o projeto SMF, estruturado com base exatamente nos ficheiros presentes na árvore visualizada e cobrindo o panorama geral, o fluxo de execução, cada ficheiro do projeto e a referência a um repositório externo para o nó receptor. -->

Este repositório contém o firmware do **nó sensor** baseado no **nRF Connect SDK** / **Zephyr OS** para hardware **nRF52840**, utilizando uma **State Machine Framework (SMF)** do Zephyr para gerir a recolha de dados ambientais, validação, transmissão UDP via **OpenThread** e períodos de repouso.

<!-- Nota: O código do dispositivo receptor (destinado a testes de recepção contínua na rede Thread / porta UDP configurada) é mantido num repositório separado, isolado da lógica de baixo consumo e da máquina de estados deste nó sensor. -->

---

## Panorama Geral da Arquitetura

O projeto organiza o funcionamento do nó sensor em etapas bem definidas dentro de uma máquina de estados (SMF):

* **Repouso / `STATE_DEEPSLEEP`:** coloca periféricos e recursos de clock em estado de baixo consumo entre os ciclos de medição, permitindo que a pilha OpenThread avance de forma assíncrona na rede.
* **Amostragem / `STATE_SAMPLING`:** ativa os recursos necessários (como clock de alta frequência e sensor de particulado em modo ativo), realiza leituras em rajada (incluindo temperatura/humidade e material particulado PM2.5/PM10) e consolida as amostras.
* **Validação / `STATE_VALIDATION`:** verifica a consistência e validade dos dados recolhidos e monta o payload textual em formato CSV (com variação de tamanho conforme a quantidade de dígitos dos valores formatados, tipicamente entre 15 e 17 bytes).
* **Transmissão / `STATE_TX`:** envia o payload gerado via UDP sobre IPv6/OpenThread (`otUdpSend`) e retorna o fluxo para o estado de repouso.

---

## Estrutura de Ficheiros do Projeto

A árvore abaixo reflete os ficheiros e diretórios presentes no projeto **SMF**:

```text
SMF/
├── build/
├── src/
│   ├── drivers/
│   │   ├── comm_thread.c
│   │   ├── comm_thread.h
│   │   ├── hfclk.c
│   │   ├── hfclk.h
│   │   ├── pms5003.c
│   │   └── pms5003.h
│   ├── main.c
│   ├── sampling.c
│   ├── sampling.h
│   ├── validation.c
│   └── validation.h
├── .gitignore
├── app.overlay
├── CMakeLists.txt
└── prj.conf
```
---

## Papel de Cada Ficheiro

### Raiz do Projeto

<!-- CMakeLists.txt: configura o sistema de build do Zephyr/nRF Connect SDK para o projeto SMF, declarando os ficheiros-fonte da aplicação e integrando os módulos/drivers necessários. -->
* **`CMakeLists.txt`:** configura o sistema de build do Zephyr/nRF Connect SDK para o projeto **SMF**, declarando os ficheiros-fonte da aplicação e integrando os módulos/drivers necessários.

<!-- prj.conf: define as opções de Kconfig do projeto (habilitação do Zephyr SMF, pilha de rede/IPv6/OpenThread, periféricos, consola/logs e demais recursos do kernel). -->
* **`prj.conf`:** define as opções de Kconfig do projeto (habilitação do Zephyr SMF, pilha de rede/IPv6/OpenThread, periféricos, consola/logs e demais recursos do kernel).

<!-- app.overlay: overlay de Devicetree para adaptar pinagens, barramentos e nós de hardware específicos do alvo no Zephyr (como UART/sensores/LEDs). -->
* **`app.overlay`:** overlay de *Devicetree* para adaptar pinagens, barramentos e nós de hardware específicos do alvo no Zephyr (como UART/sensores/LEDs).

<!-- .gitignore: especifica os ficheiros e diretórios ignorados pelo Git (como artefactos temporários ou diretórios locais de build). -->
* **`.gitignore`:** especifica os ficheiros e diretórios ignorados pelo Git (como artefactos temporários ou diretórios locais de build).

<!-- build/: diretório gerado pelo sistema de build (west / CMake) contendo configurações compiladas, objetos intermédios e imagens finais do firmware. -->
* **`build/`:** diretório gerado pelo sistema de build (`west` / CMake) contendo configurações compiladas, objetos intermédios e imagens finais do firmware.

### Núcleo da Aplicação (`src/`)

<!-- src/main.c: ponto de entrada da aplicação (main()). Inicializa hardware, gestor de clock, subsistema de amostragem e comunicação Thread, configura a máquina de estados SMF e executa o ciclo principal de transições entre estados. -->
* **`src/main.c`:** ponto de entrada da aplicação (`main()`). Inicializa hardware, gestor de clock, subsistema de amostragem e comunicação Thread, configura a máquina de estados SMF e executa o ciclo principal de transições entre estados.

<!-- src/sampling.h e src/sampling.c: definem as estruturas, constantes e rotinas de aquisição de dados em rajada (coordenando a leitura dos sensores, controlo de aquecimento/modo do PMS5003 e registo do estado de cada amostra). -->
* **`src/sampling.h` e `src/sampling.c`:** definem as estruturas, constantes e rotinas de aquisição de dados em rajada (coordenando a leitura dos sensores, controlo de aquecimento/modo do PMS5003 e registo do estado de cada amostra).

<!-- src/validation.h e src/validation.c: implementam a lógica de validação das amostras recolhidas, cálculo/consolidação dos valores válidos e formatação do payload de saída em string CSV. -->
* **`src/validation.h` e `src/validation.c`:** implementam a lógica de validação das amostras recolhidas, cálculo/consolidação dos valores válidos e formatação do payload de saída em string CSV.

### Drivers e Camada de Comunicação (`src/drivers/`)

<!-- src/drivers/hfclk.h e src/drivers/hfclk.c: encapsulam o controlo de aquisição e libertação do clock de alta frequência (HFCLK), evitando ativações redundantes e garantindo que o clock seja libertado ao entrar em repouso. -->
* **`src/drivers/hfclk.h` e `src/drivers/hfclk.c`:** encapsulam o controlo de aquisição e libertação do clock de alta frequência (`HFCLK`), evitando ativações redundantes e garantindo que o clock seja libertado ao entrar em repouso.

<!-- src/drivers/pms5003.h e src/drivers/pms5003.c: implementam a interface de comunicação e controlo de energia/modo (ativo e sleep) do sensor de material particulado PMS5003. -->
* **`src/drivers/pms5003.h` e `src/drivers/pms5003.c`:** implementam a interface de comunicação e controlo de energia/modo (ativo e *sleep*) do sensor de material particulado PMS5003.

<!-- src/drivers/comm_thread.h e src/drivers/comm_thread.c: configuram a rede OpenThread (canal, PAN ID, prefixo mesh-local, chave/nome de rede e habilitação IPv6/Thread) e expõem as funções de inicialização e envio UDP via API nativa do OpenThread (otUdpOpen / otUdpSend). -->
* **`src/drivers/comm_thread.h` e `src/drivers/comm_thread.c`:** configuram a rede OpenThread (canal, PAN ID, prefixo *mesh-local*, chave/nome de rede e habilitação IPv6/Thread) e expõem as funções de inicialização e envio UDP via API nativa do OpenThread (`otUdpOpen` / `otUdpSend`).

---

## Repositório do Nó Receptor

<!-- O código do dispositivo receptor utilizado para validar a chegada dos pacotes UDP na rede Thread fica num repositório separado (ex.: repositório dedicado ao receptor em nRF52840 DK), com a sua própria configuração de build e escopo simplificado voltado apenas à inicialização da rede Thread, abertura/associação da porta UDP e exibição contínua das mensagens recebidas. -->
<!-- https://github.com/diegomirandap/receptor -->
```[cite: 2]
