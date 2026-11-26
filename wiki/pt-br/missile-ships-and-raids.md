# Navios de mísseis e incursões

Submarinos e navios de superfície com módulos lançadores carregam mísseis reais em alas de 4, usam-nos em combate naval, só recarregam em porto e podem lançar incursões de mísseis pela tela de incursões, com um painel de salva.

**Estado:** Testado no jogo (autor, 17 e 18/11/2026): capacidade de alas por projeto de navio, regras de mísseis no combate e retirada, recarga, retorno ao porto, os acréscimos da tela Alas Aéreas por Base, a barra do seletor e o botão Back, o painel de salva e a incursão com reserva de mísseis, a ausência de reabastecimento no mar, a viagem de recarga de um único navio, e a leitura e o consumo de mísseis SAM. Implementado, não testado: o novo layout do painel de salva (páginas, lançadores terrestres, botões de ordenar e filtrar, ícones de míssil), as verificações de alcance, o dano pela força da salva, incursões de outros países e a partir de bases aéreas, aviões interceptadores na defesa, o reembolso ao cancelar, os 17 tipos de incursão com mísseis, submarinos de mísseis.

**Requisitos**
- Somente single player.
- Os dois submods ativos depois do Millennium Dawn: `Millennium Dawn - Missile VLS` e `MD Expansion` (o plugin precisa dos dois). Sem o plugin, os botões não fazem nada útil e o combate é o original; um evento avisa "Native layer not running".
- Módulos lançadores no projeto do navio (células VLS e células antiaéreas).
- Observação: os textos desta função estão só em inglês (não há arquivo de localização em português para ela). Os nomes abaixo são os do inglês.

## Como usar

### Equipar um navio
1. No designer de navios, adicione módulos de células VLS (superfície ou submarino) ou de células antiaéreas. Cada módulo soma células; o navio ganha um slot a cada 4 células.
2. No painel da frota, o botão de mísseis abre as alas de mísseis dos navios lançadores da frota. Dica: "Missiles: opens the missile wings of the launcher ships of this fleet." O botão por navio abre a tela Alas Aéreas por Base só para esse navio. Um botão **Back** (também Backspace) volta à tela de frota de onde você veio.
3. Escolha mísseis com "Select a rocket". A barra tem o filtro **Type:** (All, Guided, Hyper., Ballistic, Nuc.Ball., Nuclear, SAM) e **Per click:** (x1, x5, x10, Fill all). Shift+clique preenche todos os slots livres. Os slots ficam marcados enquanto o estoque não tem mísseis e se enchem quando o estoque chega.

### Lançar uma incursão de mísseis
1. Aperte F9 (Incursões Militares) e clique em um alvo. Na janela de preparação "Plan Raid" um painel de salva substitui as listas de unidades e origens nas incursões de mísseis.
2. Cabeçalho: "Salvo: <selecionados> / <exigidos>". Use os botões de cada linha de míssil (-10, -, +, +10, Max, Clr) para escolher os mísseis. Ligue ou desligue lançadores clicando neles. **Auto** preenche o exigido; **Confirm** segue para a janela de instância do próprio jogo.
3. Se não houver mísseis ao alcance, o painel diz "No missiles available".
4. Criar a incursão tira os mísseis escolhidos dos navios (reserva). O lançamento não gasta mais nada.

## Como funciona

### Capacidade e combate
- Uma ala tem 4 mísseis. Um navio tem slots = arredondado para cima de (células / 4). Exemplo: um submarino com 32 células VLS de submarino tem 8 slots de 4 mísseis; células antiaéreas só aceitam alas SAM.
- No combate naval seus navios lançadores decidem quantos mísseis disparar pela força do inimigo e pela experiência da tripulação: um inimigo fraco não recebe nenhum, um forte recebe até 4 por navio. Os mísseis disparados aumentam o ataque dos navios do seu lado naquele combate. Uma frota que não consegue cobrir a ameaça se retira; com grande excesso, os que menos contribuem saem.
- Depois do combate, navios que dispararam ou se retiraram são recarregados do estoque após 96 horas. Navios que se retiraram ou ficaram abaixo de 25% dos mísseis vão ao porto.

### Sem reabastecimento no mar
Um navio lançador nunca é reabastecido no mar. Em um porto amigo as alas enchem do estoque. Um navio com poucos mísseis (abaixo da metade dos slots) vai sozinho a um porto amigo, recarrega e volta à frota.

### Incursões
- O requisito da incursão conta os mísseis de todos os navios lançadores da região estratégica, não de uma única ala.
- Ataques de mísseis: 17 tipos de incursão, um por tipo de alvo (Air Base, Naval Base, Radar Station, Anti-Air Battery, Naval Headquarters, Rocket Site, Fuel Silo, Supply Node, Railway, Fossil Fuel Powerplant, Industrial Complex, Military Factory, Dockyard, Infrastructure, Coastal Bunker, Enrichment Facility, Internet Station). A preparação é de 1 dia; o dano cresce com a salva. Exemplo do teste do autor: 50 mísseis deram 58% de chance de sucesso, 100 mísseis 65%.
- O inimigo se defende com mísseis SAM e aviões interceptadores; as defesas gastam os SAM. Mísseis fora de alcance não são oferecidos.

## Dicas e erros comuns
- "No unit fulfills ..." na lista de incursões: os navios da região não têm mísseis suficientes; recarregue-os no porto.
- Um navio com hangar (porta-aviões) nunca é lançador.
- Um slot vazio continua vazio no mar (0/4); é proposital.

## Ainda não ativo / limites conhecidos
- As incursões de mísseis pelo painel não foram conferidas no jogo depois da mudança de layout.
- A doutrina SAM no combate naval não está implementada. Inimigos mistos de submarinos e superfície não foram verificados.
- As dicas dos botões novos e o texto do painel (cabeçalho, "Launchers", "Auto", "Confirm") existem só em inglês.

## Comandos de console
| Comando | O que faz | Estado |
|---|---|---|
| `mk_ui_empty show \| hide` | Lista de alas do navio: mostra ou esconde alas vazias (escondidas por padrão; vale na próxima vez que um painel de navio for aberto). | Implementado, não testado |
