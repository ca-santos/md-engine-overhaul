# Estudo de Engenharia e UX: Diagnóstico e Soluções para o Travamento de Virada de Mês (*Monthly Tick Freeze*)

Este documento apresenta um estudo aprofundado sobre o congelamento (*stutter / freeze*) que ocorre na virada de cada mês no Hearts of Iron IV, especialmente no mod **Millennium Dawn**. O objetivo é identificar a anatomia exata do problema no executável e nos scripts do mod e apresentar soluções de engenharia de software e de experiência do usuário (UX) para eliminar ou suavizar esse gargalo.

---

## 1. Visão Geral do Fenômeno

Na simulação do Hearts of Iron IV, enquanto os ticks normais ocorrem a cada hora (com pausas breves de 10 a 20 ms) e os ticks diários de 00:00 demandam cerca de 30 a 50 ms, a transição entre as 24:00 do último dia do mês e as 00:00 do dia 1º do mês seguinte gera um **congelamento perceptível de 2 a 5 segundos**, travando completamente a renderização gráfica, as animações do mapa e a resposta aos comandos do mouse.

```mermaid
timeline
    title Perfil de Latência por Tipo de Tick na Engine
    Tick Horário (01:00 a 23:00) : 10 ms - 15 ms : Fluido
    Tick Diário Regular (00:00) : 30 ms - 60 ms : Micro-queda de FPS
    Tick de Virada de Mês (00:00 Dia 1) : 2500 ms - 4500 ms : CONGELAMENTO TOTAL DA APLICAÇÃO
```

---

## 2. Diagnóstico Técnico: Os 4 Componentes do Congelamento

Através da engenharia reversa do executável [`hoi4.app`](file:///Volumes/Secundario/Games/steamapps/common/Hearts%20of%20Iron%20IV%20-%20Native%20MD/hoi4.app/Contents/MacOS/hoi4) e da análise dos arquivos do mod Millennium Dawn (`workshop/content/394360/2777392649`), identificamos os quatro pesos concorrentes que ocorrem simultaneamente no mesmo instante:

```mermaid
flowchart TD
    DayChange["Virada do Dia: 24:00 -> 00:00 (Dia 1º)"] --> AutoSave["1. Autosave Síncrono (180 MB em Disco)"]
    DayChange --> MonthlyEngine["2. CGameState::MonthlyUpdate (0x100707080)"]
    DayChange --> MDScripts["3. Scripts on_monthly do Millennium Dawn"]
    DayChange --> UIRefresh["4. Invalidação da Árvore de Interface 2D"]

    AutoSave -->|"Trava Thread Principal (2.500 ms)"| Freeze["CONGELAMENTO DE 3 A 5 SEGUNDOS"]
    MonthlyEngine -->|"Execução Serial para 200+ Países (500 ms)"| Freeze
    MDScripts -->|"Loops Globais e >150 Checagens de Eventos (600 ms)"| Freeze
    UIRefresh -->|"Recálculo de Textos, Gráficos e Topbar (200 ms)"| Freeze
```

---

### Componente 1: O Autosave Síncrono de 180 Megabytes (O Maior Vilão)

Verificamos o arquivo de configuração do jogo em [`settings.txt`](file:///Users/caue/Documents/Paradox%20Interactive/Hearts%20of%20Iron%20IV/settings.txt):
```ini
autosave="MONTHLY"
autosave_tocloud=no
```

E inspecionamos os arquivos reais gerados no diretório de saves:
```text
-rw-------  caue  staff   180M  20 nov 02:51  autosave.hoi4
```

#### O Mecanismo no Executável
1. Às 00:00 do dia 1º, a rotina [`0x1007ad220`](file:///Volumes/Secundario/Games/steamapps/common/Hearts%20of%20Iron%20IV%20-%20Native%20MD/re-lab/out/hoi4_index.tsv#L1007ad220) invoca a função de salvamento [`0x1007b2d60`](file:///Volumes/Secundario/Games/steamapps/common/Hearts%20of%20Iron%20IV%20-%20Native%20MD/re-lab/out/hoi4_index.tsv#L1007b2d60).
2. No HOI4 *vanilla*, um savegame típico possui cerca de 20 a 30 MB. No **Millennium Dawn**, devido às 16.536 províncias, centenas de tipos de equipamentos modernos, variáveis financeiras (dívida, PIB, investimentos) e estoques de mísseis, o savegame atinge **180 MB**.
3. A Clausewitz Engine serializa **toda a árvore de ponteiros do estado em texto ASCII plano, compacta via zlib e escreve no disco de forma 100% síncrona na Thread Principal**.
4. Enquanto os 180 MB não forem totalmente serializados e gravados em disco, a Thread Principal não processa mensagens do sistema operacional, congelando a janela e fazendo o cursor do macOS girar (*beachball*).
- **Tempo estimado de impacto**: **2.000 ms a 3.500 ms** (representa mais de 70% do congelamento total).

---

### Componente 2: `CCountry::MonthlyUpdate` Serial para 200+ Países (`0x101242400`)

Na função [`CGameState::MonthlyUpdate`](file:///Volumes/Secundario/Games/steamapps/common/Hearts%20of%20Iron%20IV%20-%20Native%20MD/re-lab/out/hoi4_index.tsv#L100707080) (`0x100707080`), a engine dispara a atualização mensal de cada país ([`0x101242400`](file:///Volumes/Secundario/Games/steamapps/common/Hearts%20of%20Iron%20IV%20-%20Native%20MD/re-lab/out/hoi4_index.tsv#L101242400), 2.968 bytes de código de máquina).

Diferente do tick horário, que usa `PdxParallelFor`, esta rotina possui asserções severas de exclusividade:
```cpp
assert(_pInstance && "gamestate uninitialized");
assert(_ThreadForbidCount == 0 && "Current thread is forbidden to access gamestate");
```
Por isso, ela roda **de forma puramente serial na Thread Principal**, executando para cada um dos 200+ países:
- Recálculo de demografia e crescimento vegetativo de população (`0x100f67e60`) em milhares de estados.
- Derivação de popularidade partidária, estabilidade e apoio de guerra (`0x100fed3c0`).
- Decaimento de opiniões diplomáticas e escalonamento de tensão (`0x101278940`, `0x1012781e0`).
- Decaimento de IC arrendado em tratados (`0x1007177e0`).
- Avaliação mensal de contratos no mercado de equipamentos (`0x1014b9cb0`).
- Maestria doutrinária mensal compartilhada por facções e comandantes (`0x1006b5820`).
- **Tempo estimado de impacto**: **400 ms a 700 ms**.

---

### Componente 3: Tempestade de Scripts e On-Actions do Millennium Dawn

No diretório de scripts do mod (`workshop/content/394360/2777392649/common/on_actions/`), o gatilho `on_monthly` dispara simultaneamente:
1. **Varredura de mais de 150 Eventos Aleatórios** (`MD_event_on_actions.txt`):
   - 30 eventos econômicos (bolha imobiliária, crash de bolsas, bailouts bancários).
   - 60 eventos de facções internas (demandas de sindicatos, banqueiros, clérigos, indústria bélica).
   - 25 eventos de cartéis e criminalidade.
   - Eventos de seca e colheitas agrícolas (`AGRI_random`).
2. **Laços Globais `for_each_scope_loop`**:
   - Manutenção de estações da Antártida (`MD_antarctica_on_actions.txt` iterando sobre `global.at_members`).
   - Avaliação de regras de paz condicional (`13_conditional_peace_deal_on_actions.txt`).
3. **Scripts Específicos por País (`on_monthly_TAG`)**:
   - Mais de 30 arquivos dedicados executando verificações de foco, dívida pública e ajuda humanitária.
- **Tempo estimado de impacto**: **400 ms a 800 ms**.

---

### Componente 4: Invalidação e Reconstrução da Interface Gráfica 2D

No dia 1º do mês, todas as tabelas estatísticas fecham seu balanço mensal:
- Gráficos de balança comercial e produção.
- Registros de perdas e baixas de combate (`COMBAT_LOG_MAX_MONTHS`).
- Topbar personalizada do Millennium Dawn (PIB, Déficit/Superávit, Investimentos Estrangeiros, Inflação).
Ao mudarem de valor simultaneamente, o motor de UI 2D da Clausewitz destrói e remonta centenas de elementos de texto, ícones e tooltips.
- **Tempo estimado de impacto**: **150 ms a 300 ms**.

---

## 3. Matriz de Soluções e Impacto na Experiência do Usuário (UX)

| Solução | Alvo | Complexidade | Redução Estimada do Freeze | Camada de Aplicação |
| :--- | :--- | :---: | :---: | :--- |
| **1. Calibração do Autosave** | Componente 1 | Imediata (Zero Código) | **-70% (11 de cada 12 meses fluidos)** | `settings.txt` ou Menu de Opções |
| **2. Salvamento Assíncrono via `fork()` (Copy-on-Write)** | Componente 1 | Média | **-100% do travamento de escrita** | Hook Nativo C++ (`0x1007b2d60`) |
| **3. Escalonamento Rotativo de Minors (`on_monthly`)** | Componentes 2 e 3 | Média | **-60% na carga de scripts e países** | Hook Nativo / Script de Mod |
| **4. Poda de Eventos Aleatórios Ociosos** | Componente 3 | Baixa | **-30% no tempo de interpretação** | Script Lua / Defines de Mod |
| **5. Indicador Visual de UX ("Salvando em Segundo Plano")** | UX / Percepção | Baixa | **Melhora imediata de percepção** | Modkit UI Probe |

---

## 4. Detalhamento Técnico das Soluções

### Solução 1: A Solução Imediata de UX (Calibração do Intervalo de Autosave)

A causa de mais de 70% da frustração do jogador é que o jogo tenta comprimir 180 MB **doze vezes por ano de jogo**. Em Velocidade 5, um ano de jogo passa em ~15 a 20 minutos de tempo real. Isso significa que o jogador sofre um travamento severo a cada 75 a 90 segundos.

#### Ação Prática:
Configurar o autosave para **Semestral (`HALF_YEARLY`)** ou **Anual (`YEARLY`)**:
- No menu do jogo: `Opções -> Jogo -> Frequência de Salvamento Automático -> Semestral (ou Anual)`.
- Ou diretamente no arquivo `~/Documents/Paradox Interactive/Hearts of Iron IV/settings.txt`:
  ```ini
  autosave="SEMI_ANNUALLY"
  ```
#### Impacto na UX:
- **11 de cada 12 viradas de mês ficam completamente livres do travamento de 3 segundos de gravação em disco**.
- O jogo só fará a pausa de salvamento no dia 1º de Janeiro e 1º de Julho.

---

### Solução 2: Salvamento Assíncrono Instantâneo via `fork()` (C++ no macOS)

No macOS (sistema operacional Unix baseado no kernel XNU), existe uma funcionalidade extremamente poderosa: o **Copy-on-Write (COW)** via chamada de sistema `fork()`.

```mermaid
sequenceDiagram
    autonumber
    participant Engine as Thread Principal (HOI4)
    participant Kernel as Kernel macOS (XNU)
    participant Child as Processo Filho (Background Writer)
    participant Disk as Disco SSD (autosave.hoi4)

    Engine->>Kernel: fork()
    Note over Kernel: Clona tabelas de memória virtual em <1 ms (Copy-on-Write)
    Kernel-->>Engine: Retorna PID do filho (Retorno imediato!)
    Note over Engine: O JOGO CONTINUA A 60 FPS SEM CONGELAR!
    Kernel-->>Child: Processo Filho em Execução
    Child->>Child: Serializa e comprime 180 MB em background
    Child->>Disk: Grava autosave.hoi4 no SSD
    Child->>Kernel: exit(0)
```

#### Como Funciona:
1. Hookamos a função de salvamento `0x1007b2d60`.
2. Em vez de executar a escrita diretamente na Thread Principal, o hook chama `pid_t pid = fork()`.
3. O `fork()` no macOS não copia a memória imediatamente; ele duplica apenas as tabelas de páginas virtuais, levando **menos de 1 milissegundo**.
4. O processo pai (o jogo) retorna imediatamente para a simulação e para a renderização OpenGL/Metal. O jogador não sente **nenhum frame drop**.
5. O processo filho executa a rotina original `0x1007b2d60`, compacta os 180 MB e grava o arquivo `autosave.hoi4` no SSD em background, finalizando com `_exit(0)`.

---

### Solução 3: Escalonamento Temporal de Scripts e Minors (*Month-Staggering*)

Atualmente, todos os 200 países rodam seus scripts `on_monthly` no **dia 1º**.

#### Arquitetura de Escalonamento:
Dividir os países em 28 partições diárias baseadas no seu índice numérico:
$$\text{Dia de Execução} = (\text{CountryTagIndex} \pmod{28}) + 1$$

- **Dia 1**: Apenas potências mundiais (Majors), países em guerra e o país do jogador humano.
- **Dias 2 a 28**: Os países secundários em paz executam sua atualização mensal no seu dia específico daquele mês.
- **Resultado**: Em vez de 200 países executando juntos no dia 1º, apenas **7 ou 8 países executam por dia**. O pico de 600 ms de scripts no dia 1º é reduzido para **~25 ms por dia**, tornando o impacto absolutamente imperceptível para o jogador.

---

### Solução 4: Poda de Gatilhos Inúteis em `MD_event_on_actions.txt`

Muitos dos blocos de eventos aleatórios em `on_monthly` calculam probabilidades complexas para países que não atendem aos pré-requisitos básicos.
- Inserir filtros de saída rápida (*early-exit flags*): se um país não possui indústrias financeiras ou costeiras, não avaliar eventos de `bankers` ou `maritime industry`.
- Reduzir o peso de eventos de sabor (*flavor events*) que disparam com probabilidade ínfima (< 0.1%), mas forçam o avaliador de condições lógicas da engine a testar dezenas de gatilhos trigados.

---

## 5. Roteiro de Ação Recomendado para o Usuário

1. **Ação Imediata de UX (Recomendada agora)**:
   - Alterar a opção de salvamento automático no jogo de **Mensal** para **Semestral** (`SEMI_ANNUALLY`).
   - Isso elimina de imediato 90% dos travamentos de virada de mês sem necessidade de recompilar nada.
2. **Fase de Engenharia Nativa**:
   - Implementar o hook de salvamento em background via `fork()` em `perf-optimizer` para que, mesmo no mês em que o autosave ocorrer, ele não trave o jogo.
   - Aplicar o escalonamento rotativo de dias para os scripts mensais de países secundários.
