# Navios de mísseis, aeronaves de ataque e incursões

Submarinos, navios lançadores de superfície, silos terrestres e aeronaves equipadas levam ou usam mísseis reais do estoque, combatem com doutrina de salva naval, só recarregam em portos amigos e lançam incursões coordenadas pelo painel de salva.

**Estado:**
- **Testado no jogo:** capacidade de alas por projeto de navio, regras de mísseis em combate e retirada, recarga de 96 h, retorno ao porto, botões na tela Alas Aéreas por Base, barra do seletor e botão **Back**, ausência de reabastecimento no mar, viagem de recarga de um único navio, leitura e consumo de mísseis SAM, os 7 ícones de ataques navais por estado, o novo painel de salva v3 (abas **Launchers** e **Planes**, ícones de navio/aeronave, dicas, lançadores no mapa e clique direito para focar a câmera), criação de incursões aéreas com reserva do estoque, criação automática de alas em navios da IA e incursões da IA por navios e aeronaves em guerras forçadas.
- **Implementado, não testado:** redução a 0% da chance de falha crítica em salvas grandes (`raid_disaster`), bônus de radar do estado-alvo no duelo SAM/interceptadores, incerteza das defesas por inteligência (`unknown` / `about`), lançamento/conclusão/reembolso de incursões aéreas do jogador, dano em construções e gasto de mísseis ao fim de incursões da IA, crescimento acima de 200% em rolagem real e o comando `mk_ui_empty`.

**Requisitos**
- Somente single player.
- `MD Expansion` ativo no playset depois de `Millennium Dawn: A Modern Day Mod` (o antigo submod `Millennium Dawn - Missile VLS` foi aposentado). Sem o plugin nativo, os botões não fazem nada útil e o combate continua o original; um evento avisa `"Native layer not running"`.
- Para navios: módulos de células VLS (superfície ou submarino) ou células antiaéreas navais no projeto do navio.
- Para aeronaves: células aéreas terrestres ou embarcadas com módulos de armamento compatíveis (Medium/Heavy/Naval/Internal Medium Hardpoint, Bomb Bay, Internal Bomb Bay ou Palletized ALCMs) e mísseis no estoque do país.

## Como usar

### Equipar um navio lançador
1. No designer de navios, adicione módulos de células VLS (superfície ou submarino) ou células antiaéreas navais. Cada 4 células adicionam 1 slot de ala (arredondado para cima).
2. No painel da frota, clique no botão de mísseis (dica em inglês: `"Missiles: opens the missile wings of the launcher ships of this fleet."`) ou no botão por navio para abrir **Alas Aéreas por Base**. Clique em **Back** (ou aperte `Backspace`) para voltar à tela de frota.
3. Clique em `"Select a rocket"` para escolher os mísseis. A barra traz **Type:** (`All`, `Guided`, `Hyper.`, `Ballistic`, `Nuc.Ball.`, `Nuclear`, `SAM`) e **Per click:** (`x1`, `x5`, `x10`, `Fill all`). `Shift+clique` preenche todos os slots livres. Slots sem estoque ficam marcados e se enchem assim que houver mísseis produzidos.

### Lançar uma incursão de mísseis (Launchers ou Planes)
1. Aperte `F9` (Incursões Militares) e clique em um alvo. Na janela `"Plan Raid"`, o **painel de salva** substitui as listas de unidades e origens nas incursões de mísseis.
2. Escolha a aba de lançamento no topo do painel:
   - **Launchers**: reúne mísseis dos seus navios, submarinos e silos terrestres ao alcance. Os lançadores ativos aparecem no mapa; **clique com o botão direito** em uma linha para centralizar a câmera no lançador, ou **clique com o esquerdo** para ligá-lo/desligá-lo.
   - **Planes**: lança mísseis do estoque do país usando alas de aeronaves em bases aéreas ou porta-aviões. Alterne entre **Wing: auto** (lista bases; **Confirm** escolhe uma ala) e **Wing: manual** (lista alas agrupadas por base e modelo de aeronave; clique em um ou vários cartões para somar suas capacidades).
3. Use `-10`, `-`, `+`, `+10`, `Max`, `Clr` em cada linha de míssil para montar a salva (`Salvo: <selecionados> / <exigidos>`), ou clique em **Auto** para preencher o mínimo exigido. Use os menus de filtro por classe/família e os botões de ordenação (mais próximo/distante, maior/menor estoque) para navegar pelas páginas.
4. Clique em **Confirm** para passar a salva à janela da incursão e crie/lance normalmente.
   - Criar a incursão reserva os mísseis nos navios (ou no estoque do país na aba **Planes**). O lançamento não gasta nada além disso. Cancelar antes do lançamento devolve a reserva.
   - Se nenhum míssil alcançar o alvo, o cabeçalho exibe `"No missiles available"` (ou `"No aircraft can launch this raid"` se a origem não aceitar aeronaves).

## Como funciona

### Capacidade naval, combate e logística de porto
- Cada ala de míssil em navio comporta **4 mísseis**. Slots por navio = `arredondado para cima(células / 4)` (1 a 256). Células antiaéreas (`module_naval_ammo_air_defense_1..8`) dão de 8 a 32 células que só aceitam alas **SAM**. Navios com hangar real (porta-aviões) nunca viram lançadores.
- No combate naval, navios lançadores calculam a salva (`1–4` mísseis por navio) pela força inimiga e pela experiência da tripulação, aumentam o ataque de superfície durante a batalha, destacam excedentes fracos (`C >= 1`) e ordenam retirada se não cobrirem a ameaça (`C < 0.35`).
- **Sem reabastecimento no mar:** navios lançadores nunca recarregam no mar. Após um combate (espera de `96` horas de jogo) ou ao cair abaixo da metade dos slots (ou `<= 25%` após combate), o navio se destaca sozinho até um porto amigo, recarrega do estoque e retorna à frota.

### Capacidade e alcance de mísseis lançados por aeronaves
<!-- fonte: plugins/missile-system/data/balance.json air_launch -->
- **Alcance:** o míssil percorre seu alcance total `R_m` primeiro; a aeronave só precisa voar a diferença `p = max(0, d - R_m)` dentro do seu raio de missão.
- **Capacidade por módulo de arma (mísseis por slot, níveis Nv1–Nv6):**
  A tecnologia do míssil libera o tipo de míssil; o nível do módulo define quantos cabem por slot. Light Hardpoint, Internal Light Hardpoint, A2A, CAS e canhões não levam mísseis de incursão. Slots nucleares estão em `0` para todas as aeronaves.

| Módulo (fuselagem terrestre) | Cruzeiro (Nv1–Nv6) | Hipersônico (Nv1–Nv6) | Balístico (Nv1–Nv6) |
|---|---|---|---|
| Medium / Naval / Internal Medium Hardpoint | 0, 1, 1, 2, 2, 2 | 0, 0, 0, 1, 1, 1 | 0, 0, 0, 0, 0, 0 |
| Heavy Hardpoint | 0, 2, 2, 3, 3, 4 | 0, 1, 1, 1, 2, 2 | 0, 1, 1, 1, 1, 2 |
| Bomb Bay | 6, 10, 12, 12, 14, 14 | 1, 2, 3, 3, 4, 4 | 2, 2, 2, 2, 3, 3 |
| Internal Bomb Bay (somente Nv2) | 0, 8, 0, 0, 0, 0 | 0, 1, 0, 0, 0, 0 | 0, 0, 0, 0, 0, 0 |
| Palletized ALCMs (transporte, nível único) | 12 | 0 | 0 |

| Módulo (fuselagem embarcada `cv_`) | Cruzeiro (Nv1–Nv6) | Hipersônico (Nv1–Nv6) | Balístico (Nv1–Nv6) |
|---|---|---|---|
| Medium / Naval / Internal Medium Hardpoint | 0, 1, 1, 1, 2, 2 | 0, 0, 0, 0, 1, 1 | 0, 0, 0, 0, 0, 0 |
| Heavy Hardpoint | 0, 1, 2, 2, 2, 3 | 0, 0, 1, 1, 1, 2 | 0, 0, 0, 0, 0, 0 |

| Limite por aeronave (após somar slots) | Cruzeiro | Hipersônico | Balístico | Nuclear |
|---|---|---|---|---|
| Fuselagem pequena (Small) | 2 | 0 | 0 | 0 |
| Fuselagem média (Medium) | 4 | 1 | 1 | 0 |
| Fuselagem grande (Large) | 24 | 8 | 4 | 0 |

### Defesas aéreas, radar, inteligência e dano
<!-- fonte: plugins/missile-system/data/balance.json strike -->
- **Duelo de defesa:** alas SAM ao alcance disparam até **4** tiros por míssil (consumindo SAMs). Interceptadores em missão de interceptação na região estratégica do alvo engajam até **2** mísseis por avião (sem se perder). Se o estado-alvo tiver estação de radar, os defensores recebem bônus de **+25%** na chance por tiro (teto de `95%`).
- **Sucesso e falha crítica:** o termo de salva atinge o bônus cheio padrão em **200%** (`full_ratio = 2.0`) dos mísseis exigidos após interceptação e continua crescendo em escala logarítmica (`+0.75` bônus extras até `5000%`). A falha crítica (desastre) cai linearmente entre `100%` e `200%` da razão de salva (incluindo o seletor de Risco). Os fatores de script `anti_air`, `radar` e `interception` do alvo são substituídos pelo duelo real nas incursões do painel.
- **Dicas filtradas por inteligência:** abaixo de **20** de inteligência no alvo, defesas, interceptações previstas, efeito da salva e carga de dano aparecem como `unknown`. Entre **20** e **100**, os valores mostram `about` com margem de erro; em **100**, aparecem exatos. O combate real sempre usa os números verdadeiros.
- **Dano em construções:** cada míssil que passa soma `(ataque / 30)` impactos de referência (bombardeio estratégico para alvos econômicos; ataque terrestre para alvos militares), dividido pela dureza do alvo (teto de **12** níveis) e multiplicado por `x1` (sucesso limitado), `x1.5` (sucesso) ou `x2` (sucesso crítico):

| Impactos por nível de construção | Construção alvo |
|---|---|
| `4` / `5` / `6` / `8` | Estação de Radar (`4`), Silo de Combustível (`5`), Bateria Antiaérea (`6`), Estação de Internet / Base de Foguetes (`8`) |
| `10` / `15` / `20` / `25` | Usina Fóssil (`10`), QG Naval / Nó de Suprimento (`15`), Base Aérea (`20`), Base Naval (`25`), Padrão (`25`) |
| `30` / `35` / `40` / `80` / `120` | Ferrovia (`30`), Fábrica Militar / Estaleiro (`35`), Complexo Industrial / Infraestrutura (`40`), Bunker Costeiro (`80`), Instalação de Enriquecimento (`120`) |

### Tipos de incursão, tempos e suporte à IA
<!-- fonte: md-expansion/tools/raid_balance.json e plugins/missile-system/data/balance.json ai_wings -->
- **17 ataques de mísseis por navio:** um tipo por construção (`3–14` dias de preparo; `30–180` dias de recarga por alvo). Sete tipos econômicos/infraestrutura (`rail_way`, `infrastructure`, `internet_station`, `industrial_complex`, `arms_factory`, `fuel_silo`, `dockyard`) agrupam-se por estado com distintivos próprios.
- **Origens ampliadas e tempos rebalanceados:** `divisions_cruise_missile_strike`, `cruise_missile_port_strike` e `naval_headquarters_strike` passam a aceitar `carrier` e `air_base` (`7–10` dias de preparo; `60–120` de recarga). Ataques aéreos/porta-aviões do MD preparam em `14–30` dias com `60–180` dias de recarga por alvo. A IA planeja incursões a cada `14` dias (evitando repetir o mesmo alvo por `120` dias).
- **Suporte à IA:** países da IA com >20 / >50 / >100 fábricas militares ampliam linhas de mísseis; 16 países recebem estoque inicial; navios da IA criam até **6** alas VLS/SAM automaticamente (`ceil(células / 4)`) além de alas nucleares em cerca de 1 a cada 3 submarinos com `>= 8` células de ataque; e a IA lança incursões de mísseis por navios e aeronaves em guerra (evitando alvos de 35–120 impactos/nível com salvas pequenas de 20 mísseis).

## Dicas e erros comuns
- `"No unit fulfills ..."` na lista de incursões: os lançadores da região não têm mísseis suficientes ao alcance; recarregue os navios em porto ou use a aba **Planes**.
- `"Choose at least one wing that launches"` / `"The chosen wings cannot carry the salvo"`: no modo **Wing: manual**, selecione uma ou mais alas cuja capacidade somada comporte cada família de míssil escolhida.
- Slots vazios (`0/4`) continuam visíveis no mar de propósito para recarregar automaticamente ao voltar ao porto.

## Ainda não ativo / limites conhecidos
- Os slots nucleares em aeronaves estão todos em `0` no `balance.json`; aeronaves não lançam incursões nucleares enquanto não forem configurados ali.
- A doutrina SAM em combate naval (consumo de SAM dos navios contra aviões inimigos) não está implementada.
- Os botões, abas, filtros e dicas do painel de salva estão apenas em inglês (apenas os nomes e descrições das 17 incursões de mísseis de navios têm localização em português brasileiro no arquivo `mk_raids_l_braz_por.yml`).
- Somente single player.

## Comandos de console
| Comando | O que faz | Estado |
|---|---|---|
| `mk_ui_empty show \| hide` | Lista de alas do navio: mostra ou esconde alas vazias de hangar (escondidas por padrão; vale na próxima vez que um painel de navio abrir). | Implementado, não testado |
