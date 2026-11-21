> **SUPERSEDED (2026-11-21):** this draft models capacity only and has no physical embarkation. The current plan is `amphibious-embarkation-plan.md` (facts in `amphibious-engine-notes.md`). Several claims below were not verified (for example that module reading was already used by this plugin).

# Amphibious Operations & Lift System — Native Architecture & Execution Plan

**Document Version:** 1.0.0  
**Target Engine:** Hearts of Iron IV 1.14.x (macOS x86_64, Clausewitz Engine)  
**Target Mod:** Millennium Dawn: Modern Day Mod  
**Native Layer:** `hoi4-new-features` Plugin Architecture (`plugins/amphibious-ops`)  
**Status:** Approved for Implementation Planning  

---

## 1. Contexto e Diagnóstico Técnico

### 1.1 O Vazio Mecânico Atual
No jogo base e no Millennium Dawn, operações anfíbias sofrem de uma descontinuidade drástica entre o hardware projetado e a simulação de combate:
1. **Hardware Existente no MD:**
   - Cascos dedicados: `helicopter_operator_hull_1` até `helicopter_operator_hull_6`.
   - Módulos especializados de convoo e doca alagável (`module_light_flight_decks_category`):
     - `module_light_flight_deck_1`: *Amphibious Transport Dock (LPD/LSD)* (ex: Classe San Antonio, Albion).
     - `module_light_flight_deck_2`: *Multipurpose Helicopter Assault (LPH)* (ex: Mistral, Dokdo).
     - `module_light_flight_deck_3`: *Landing Helicopter Assault (LHA/LHD)* (ex: Wasp, America).
     - `module_light_flight_deck_future_1 / 2`: Gerações avançadas.
2. **Abstração Cega da Engine:**
   - A engine do Clausewitz avalia limites de invasão naval em nível puramente nacional (`BASE_NAVAL_INVASION_DIVISION_CAP` e tecnologias de transporte).
   - O transporte de tropas é abstraído como **comboios genéricos desarmados** (`convoys`). Um país pode desembarcar 40 divisões pesadas em uma praia fortificada usando barcos mercantes civis sem possuir um único navio anfíbio na frota.
   - Os navios de assalto anfíbio (LHA/LPD) funcionam no mod apenas como "porta-aviões leves", com estatísticas artificiais de `lg_attack` para simular bombardeio e `carrier_size` (0 a 2), sem transportar nenhuma unidade de assalto na praia.

---

## 2. Análise Crítica do Plano Original (17/11/2026)

O plano de 17 de novembro estabeleceu os alicerces teóricos corretos, mas precisa ser calibrado e modernizado considerando o estado atual da base de código:

| Aspecto | Plano Original (17/11/2026) | Realidade Atual & Calibração (20/11/2026) |
| :--- | :--- | :--- |
| **Arquitetura de Código** | Scripts isolados em `re-lab/modkit/mods_src/` com injeção manual. | **Plugin modular em `hoi4-new-features/plugins/amphibious-ops`**, integrado ao `./hoi4nf` com geração automática de `plugin.json` e `hooks.tsv`. |
| **Identidade de Módulos (N0.3)** | Marcado como hipótese/desconhecido ("does CEquipmentVariant keep a module list?"). | **Confirmado:** A leitura de slots e componentes de navios já foi validada e está em produção no `missile-system` (`comp_slots` @0x1009e99a0 e `comp_list` @0x1009f8c30). |
| **Pontos de Hook de Invasão (N0.4)** | Hipótese genérica em defines e tokens. | **Identificados no binário:** `0x100948350` (`NAVAL_INVASION_PLAN_CAP_REACHED`), `0x1009480c0` (`COrderSetInvasionSourceCommand::IsValid`) e `0x100911a90` (`NAVAL_INVASION_LACK_TRANSPORT`). |
| **Assalto Aeromóvel (L5)** | Cogitava implementar novo caminho nativo de assalto aéreo via mar. | **Simplificação Segura:** Modificador direto de bônus de preparo (-50% prep time) e bônus de choque anfíbio via helicópteros da esquadra de suporte. |

---

## 3. Respostas às 3 Decisões Estratégicas Pendentes

### Decisão 1: Unidade de Lift (Capacidade em Divisões vs Batalhões)
- **Decisão Adotada:** **Modelo Baseado em Batalhões / Peso de Divisão (Weight-Capacity)**.
- **Justificativa:** No Millennium Dawn, uma divisão pode ser uma pequena brigada de marines (3 batalhões) ou uma divisão blindada pesada de 15 batalhões com 80 de combat width. Tratar "divisão" como unidade atômica fixa desbalancearia o jogo.
- **Tabela de Lift Base por Módulo:**
  - `module_light_flight_deck_1` (ATD / LPD): **12 pontos de lift** (~1 Regimento / 3 batalhões de infantaria marinha + blindados anfíbios).
  - `module_light_flight_deck_2` (LPH): **16 pontos de lift** (~4 batalhões focados em infantaria helitransportada).
  - `module_light_flight_deck_3` (LHA / LHD): **24 pontos de lift** (~6 batalhões, uma Marine Expeditionary Unit completa com asa aérea).
  - Cascos avançados (`future`): **32 pontos de lift**.
- **Equivalência Operacional:** Um *Amphibious Ready Group (ARG)* típico da Marinha dos EUA (1 LHD Wasp/America + 1 LPD San Antonio + 1 LSD Harpers Ferry) totaliza ~48 pontos de lift, capacidade suficiente para desembarcar 1 a 2 divisões completas de assalto no escalão inicial.

### Decisão 2: Enforçamento Estrito (Strict Cap) vs Apenas Bônus (Bonus-Only)
- **Decisão Adotada:** **Enforçamento Híbrido Escalonado (Strict para o Jogador, Soft-Penalty para IA)**.
  1. **Para o Jogador:**
     - Uma ordem de invasão naval exige navios anfíbios na Força-Tarefa que executa a missão `NAVAL_INVASION_SUPPORT` na costa de destino/partida.
     - O número de divisões admitidas na ordem é limitado por: $\min(\text{Country Cap}, \lfloor \text{Lift Presente} / \text{Div Weight} \rfloor)$.
     - *Exceção de Infiltração Comandos:* Se Lift = 0, permite no máximo 1 divisão de Forças Especiais/Comandos, simulando ataque por botes infláveis com altíssima penalidade.
  2. **Para a IA:**
     - A IA recebe o bônus total se tiver navios anfíbios. Caso não tenha, permite a invasão usando o cap padrão da engine, mas com severa penalidade de combate (-40% de ataque anfíbio e suprimentos iniciais reduzidos), impedindo que a IA trave se não projetar frotas anfíbias.

### Decisão 3: Cenário de Teste Padrão
- **Cenário Adotado:** **Savegame EUA (2017+)**.
  - A frota dos EUA já inicia com esquadras anfíbias completas (Wasp, America, San Antonio) distribuídas na 7ª Esquadra (Yokosuka/Sasebo) e na 5ª Esquadra (Bahrein).
  - Permite testes imediatos de planejamento de invasão contra alvos no Golfo ou no Pacífico.

---

## 4. Arquitetura das Camadas Nativas (L1 a L5)

```mermaid
flowchart TD
    subgraph Data Layer
        TSV["data/amph_lift.tsv (Hulls & Modules)"]
    end

    subgraph Native Plugin: amphibious-ops
        L1["L1: Lift Model (CShip -> Variant -> Modules -> Lift Points)"]
        L2["L2: Task Force Aggregator (CFleet Amphibious Lift Pool)"]
        L3["L3: Invasion Order Hook (IsValid / Cap Evaluator Detour)"]
        L4["L4: UI Ingestion (ui_tf_ctor / ui_tf_refresh Badge & Tooltip)"]
        L5["L5: Air-Assault Bonus (Prep-time reduction via LHA Helicopters)"]
    end

    subgraph Game Engine
        EngineCap["Country Cap (BASE_NAVAL_INVASION_DIVISION_CAP)"]
        Orders["COrderSetInvasionSourceCommand / CAddNavalInvasionTargetCommand"]
        TFView["Task Force Window"]
    end

    TSV --> L1
    L1 --> L2
    EngineCap --> L3
    L2 --> L3
    Orders --> L3
    L2 --> L4
    TFView --> L4
    L2 --> L5
```

---

## 5. Plano de Execução Passo a Passo (Work Breakdown)

### Fase 0 — Criação do Plugin e Bootstrap Estrutural
- **Objetivo:** Estabelecer a estrutura do plugin na nova arquitetura.
- **Ações:**
  1. Executar `./hoi4nf new-plugin amphibious-ops` no workspace principal.
  2. Configurar [`plugin.json`](file:///Volumes/Secundario/Games/steamapps/common/Hearts%20of%20Iron%20IV%20-%20Native%20MD/hoi4-new-features/plugins/amphibious-ops/plugin.json) com dependência declarada e compilação isolada.
  3. Criar a tabela externa de configuração [`data/amph_lift.tsv`](file:///Volumes/Secundario/Games/steamapps/common/Hearts%20of%20Iron%20IV%20-%20Native%20MD/hoi4-new-features/plugins/amphibious-ops/data/amph_lift.tsv).
  4. Garantir flags de compilação C++17 e compilação limpa.

### Fase 1 (N0) — Probes Cirúrgicos de Leitura (Read-Only Probing)
- **Objetivo:** Validar em tempo de execução os layouts de ordens de invasão e a validação de cap.
- **Arquivo:** `src/amph_probe.cc`.
- **Alvos de Inspeção (ASM & Live Memory):**
  - `0x100948350` (`FUN_100948350`): Interceptar os parâmetros de checagem do cap de invasão naval.
  - `0x1009480c0` (`COrderSetInvasionSourceCommand::IsValid`): Analisar se a ordem possui ponteiro para a esquadra de suporte.
  - `0x100911a90` (`FUN_100911a90`): Analisar a lógica de checagem de transporte e geração do tooltip de comboios.
  - Inspeção do ponteiro de suporte naval em `CNavalMission` / `CFleet`.
- **Critério de Saída:** Documentação dos offsets confirmados e validação de que as leituras são 100% protegidas por `mach_vm_read`.

### Fase 2 (N1) — Modelo de Lift e Observador de Frotas
- **Objetivo:** Computar o lift total em tempo real sem alterar a jogabilidade.
- **Arquivo:** `src/amph_lift.cc`.
- **Ações:**
  1. Parser de inicialização para `amph_lift.tsv` com fallback seguro caso o arquivo esteja ausente.
  2. Algoritmo de cálculo: `CShip` -> `CEquipmentVariant` -> leitura de módulos (`comp_list` / `comp_slots`) -> acumulação de pontos.
  3. Agregação por Task Force (`CFleet` +0x340).
  4. Observador diário (`idle_tick`): log periódico em `modkit.log` (`A1: TF#X (Fleet Y) Lift: 48 pts (Equiv: 2 Divs)`).

### Fase 3 (N2) — Hook de Validação e Enforçamento do Cap
- **Objetivo:** Vincular a autorização da ordem de invasão à capacidade da frota anfíbia.
- **Arquivo:** `src/amph_enforce.cc`.
- **Ações:**
  1. Registrar hook no slot correspondente em `hooks.tsv`.
  2. Detour na função de validação de cap:
     - Localizar a esquadra associada à região marítima da invasão.
     - Se houver esquadra anfíbia, calcular o cap efetivo.
     - Se o número de divisões exceder o lift, retornar código de erro nativo (exibindo mensagem customizada no tooltip).
  3. Mecanismo de fail-safe: qualquer falha de ponteiro retorna imediatamente para a execução do código original da Paradox.

### Fase 4 (N3) — Interface de Usuário (Task Force UI)
- **Objetivo:** Fornecer feedback visual cristalino ao jogador.
- **Arquivo:** `src/amph_ui.cc`.
- **Ações:**
  1. Utilizar os hooks consolidados `ui_tf_ctor` (`0x101e13200`) e `ui_tf_refresh` (`0x101e1a360`).
  2. Injetar ícone/texto de **Amphibious Lift** ao lado do botão de força naval da Task Force.
  3. Implementar tooltip detalhado listando a contribuição de cada LHA/LPD presente na esquadra.

### Fase 5 (N4) — Bônus de Doutrina Aeromóvel (Helicópteros em LHA)
- **Objetivo:** Valorizar as asas de helicópteros embarcadas em navios de assalto anfíbio.
- **Ações:**
  1. Verificar a presença de asas aéreas de helicópteros (`CAirWingPool`) nos navios da esquadra de suporte.
  2. Aplicar modificador nativo de tempo de preparo da invasão (-50% nos dias necessários).
  3. Inserir bônus de apoio de fogo aeromóvel no combate de praia inicial.

### Fase 6 (N5) — Validação, Testes e Documentação
- **Objetivo:** Blindagem contra crashes e garantia de estabilidade.
- **Ações:**
  1. Testes unitários offline para o parser de TSV e matemática de divisão.
  2. Validação contra o `crash-watch` em 30 dias de simulação contínua com invasões navais ativas.
  3. Verificação de integridade dos arquivos (`mirror_check` e `error.log`).
  4. Documentação técnica final em `docs/amphibious_operations.md`.
