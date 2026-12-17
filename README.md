# HorseMenu BR

Menu interno em C++ (baseado em YimMenu / Terminus) customizado para **Red Dead Redemption 2 / Red Dead Online** no PC, com foco em interface em português, estabilidade em sessões públicas, proteção contra abusos de rede e utilidades de mundo/imersão.

## Principais destaques

* **Interface & UX**
  * Tema visual **Xbox Classic** com janela redimensionável e restrições para evitar cortes em colunas.
  * Identidade **HorseMenu BR** e remoção do botão de descarregar direto na barra principal (para evitar quedas acidentais do jogo).
  * Tradução das principais abas e submenus para português (`Jogador`, `Teleporte`, `Rede`, `Jogadores`, `Mundo`, `Recuperacao`, `Configuracoes`, `Depuracao`).
* **Proteções & Estabilidade**
  * Bloqueio de *sync/clone floods*, anexos forçados, explosões, fogo/raios, partículas (`PTFX`), comandos remotos e eventos de script abusivos.
  * *Cooldown* em notificações e logs para reduzir travamentos durante ataques de *spam*.
  * Quarentena automática por RID para atacantes detectados, com opção de *auto-ghost* em `ShouldBlockSync.cpp` / `Settings.cpp`.
* **Mundo, Spawners & Imersão**
  * Spawner de objetos com posicionamento frontal, congelamento opcional, rotação, ajuste de altura e lista de itens criados na sessão.
  * Interações rápidas (sentar em objetos/chão, instrumentos e ações de fumar/beber).
  * Spawner de barcos com verificação de altura de água (`WATER::GET_WATER_HEIGHT` / `WATER::GET_WATER_HEIGHT_NO_WAVES`).

## Compilação (CI/CD)

O projeto utiliza **GitHub Actions** (`.github/workflows/ci.yml`) para compilar a DLL automaticamente (geralmente em torno de 15–17 minutos, dependendo da fila e do cache).

1. Faça o commit das alterações na branch configurada.
2. Acompanhe a execução em **Actions > CI**.
3. Após concluir com sucesso, baixe o artefato **`binary`** e extraia o `.dll` gerado.

## Como usar (visão geral)

1. Abra o **Red Dead Redemption 2** e entre no modo desejado.
2. Injete a DLL compilada utilizando uma ferramenta compatível com o seu ambiente de testes.
3. Revise as opções em **Configuracoes > Protecoes** conforme a sua preferência (por exemplo, `userelaycxns` permanece desativado por padrão devido ao impacto potencial na conexão).

## Aviso & Responsabilidade

Este repositório é um projeto de estudo e modificação de interface/rede em C++. O uso de ferramentas em modos online pode violar Termos de Serviço e resultar em restrições ou banimento de conta; o uso é de inteira responsabilidade de quem executa.

## Créditos

* Base original: **YimMenu / Terminus** (e comunidade de pesquisa de estruturas/natives do RDR2).
* Customizações BR, traduções e ajustes de proteção: **HorseMenu BR**.
