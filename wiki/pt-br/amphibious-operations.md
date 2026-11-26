# Operações anfíbias

Divisões são levadas em forças-tarefa anfíbias (navios com casco de operador de helicópteros e módulos de convés anfíbios), navegam com elas e desembarcam em um porto ou em uma praia.

**Estado:** Testado no jogo (dono do projeto, 26/11/2026): o fluxo de embarque, os ícones das divisões embarcadas nos contadores navais, o desembarque, o relatório de slots dos navios e as dicas de navios e frotas (verificados antes das últimas edições). Implementado, não testado: as mensagens de recusa na tela, o desembarque contra defensores, o caminho da invasão planejada, o vínculo das asas aéreas e os efeitos que mudam a preparação e a organização do desembarque (veja [Unidade Expedicionária](expeditionary-unit.md)).

**Requisitos**
- Somente single player. O plugin chama o motor diretamente e não é seguro em multiplayer.
- O submod `MD Expansion` precisa estar ativo no playset (sem ele o plugin não inicia), acima do Millennium Dawn.
- Uma força-tarefa com ao menos um navio de casco de operador de helicópteros e um módulo de convés anfíbio (veja [Designer de navios: módulos anfíbios](ship-designer-amphibious.md)).
- As divisões precisam pertencer a uma Unidade Expedicionária e ter uma função primária (veja [Unidade Expedicionária](expeditionary-unit.md)).
- Para o embarque de assalto, a divisão precisa ser anfíbia e não pode ser mais larga que o limite das barcaças de desembarque da sua tecnologia.

Observação: os textos dos botões **Embark** e **Land** e suas dicas ainda não existem no arquivo de localização em português; no jogo em português eles aparecem como no arquivo em inglês (ou como a chave de texto). Os nomes abaixo são os do arquivo em inglês.

## Como usar

### Embarcar em um porto
1. Atraque uma força-tarefa anfíbia em um porto seu e selecione-a.
2. No painel da força-tarefa clique em **Embark** (ao lado do botão do editor de composição). O mapa muda para a visão de exércitos, centrado no porto. O modo de embarque começa e aparece o botão **Pick troops** (dica em inglês: selecionar as divisões a embarcar no mapa; devem estar neste porto; clique para cancelar).
3. Selecione as divisões que estão nesse porto: clique em uma ou arraste uma caixa. Mantenha a seleção parada por um instante.
4. Se a força-tarefa puder carregá-las, elas somem do mapa e aparecem como um ícone no contador naval (número de divisões, barras de força e organização). Se não puder, nada embarca e uma mensagem diz o motivo (veja "Dicas e erros comuns").
5. Para cancelar, clique em **Pick troops** de novo ou selecione algo que não possa ser embarcado.

Divisões embarcadas não recebem ordens. Passe o mouse no ícone para ver a dica do grupo (nome da Unidade Expedicionária, coesão, divisões com função, largura, força, organização); clique para selecionar todas as divisões embarcadas. Cada força-tarefa tem um exército permanente, com o nome dela: as divisões embarcadas vão para ele e continuam nele depois do desembarque.

### Desembarcar em um porto seu
1. Selecione a força-tarefa no porto e clique em **Land**.
2. As divisões desembarcam de imediato.

### Desembarcar em uma praia
1. Selecione a força-tarefa no mar e clique em **Land**.
2. O mapa muda para a visão de exércitos e marca as províncias costeiras ao lado da força-tarefa onde você pode desembarcar: suas próprias ou de um país com quem você está em guerra.
3. Clique com o botão direito em uma província marcada. Esc cancela.
4. Após o tempo de preparação, as divisões desembarcam nessa província. A organização cai na chegada, como em uma invasão naval normal.

### Invasão planejada
A província marítima de uma força-tarefa com divisões embarcadas é aceita como origem no planejador normal de invasões navais do exército. Quando a ordem planejada está em execução e pronta, o plugin desembarca as divisões. Estado: Testado no jogo (comentário do dono, parcial); a ordem completa a partir do painel do exército, depois de toda a preparação, não foi testada.

## Como funciona

### Slots
Cada navio anfíbio tem slots por tipo, medidos em largura de combate: **Tropas**, **Aviação** e **Blindados / Pesado**. Eles vêm do módulo de convés instalado no slot Battery mais um bônus do nível do casco. Uma divisão ocupa tantos slots quanto a sua largura de combate (largura 20 ocupa 20 slots).

| Função da divisão | Slots usados |
|---|---|
| Infantaria, Comando, Fogos, Logística | Tropas |
| Blindados | Blindados / Pesado; a força-tarefa precisa de um navio com Doca Alagável e Convés de Veículos |
| Aviação | Aviação; a força-tarefa precisa de um navio com Convés de Voo |
| Incursão | Tropas primeiro; se faltarem, slots de Aviação livres de navios com Convés de Voo |

As maiores demandas são alocadas primeiro (Blindados, depois Aviação, depois Incursão, depois as demais). Uma divisão vai em um só navio se couber; senão é dividida entre os navios compatíveis da força-tarefa. Um navio reservado para outra Unidade Expedicionária é ignorado.

<!-- bônus de casco: plugins/amphibious-ops/data/meu_config.json ship_modules.hull_bonus_per_tier -->
Bônus de casco somado aos slots do módulo:

| Casco | Tropas | Aviação | Blindados / Pesado |
|---|---|---|---|
| Casco de Porta Helicópteros nível 1 | +1 | +0 | +0 |
| Casco de Porta Helicópteros nível 2 | +2 | +1 | +1 |
| Casco de Porta Helicópteros nível 3 | +3 | +2 | +2 |
| Casco de Porta Helicópteros nível 4 | +4 | +2 | +2 |
| Casco de Porta Helicópteros nível 5 | +5 | +3 | +3 |
| Casco de Porta Helicópteros nível 6 | +6 | +4 | +4 |

Os slots de cada módulo de convés estão em [Designer de navios: módulos anfíbios](ship-designer-amphibious.md).

### Modo de assalto e modo administrativo
- **Assalto** usa 75% dos slots dos navios. Só divisões anfíbias dentro do limite de largura podem embarcar. Estado da regra dos 75%: Implementado, não testado.
- **Administrativo** usa 100% dos slots e aceita divisões acima do limite de largura e divisões não anfíbias. Troca-se com um comando de console (veja abaixo); não há botão.

### Limite de largura por tecnologia
As tecnologias de barcaça de desembarque aumentam o limite de largura do embarque de assalto e liberam funções da Unidade Expedicionária.

### Nível da tecnologia de barcaça

| Nível da tecnologia de barcaça | Limite de largura de assalto | Libera |
|---|---|---|
| 1 | 8 | Comando, Infantaria |
| 2 | 12 | Fogos, Logística |
| 3 | 18 | Blindados |
| 4 | 24 | Aviação, Incursão |
| 5-10 | 36 | - |

### Organização e suprimento
- A organização é mantida durante o embarque. Funções e navios de apoio mudam a velocidade de recuperação e quanto tempo a força aguenta no mar (veja [Unidade Expedicionária](expeditionary-unit.md)). A sustentação no mar começa em 15 dias; depois disso uma divisão embarcada perde 8% da organização máxima por dia. Estado: Implementado, não testado.
- Unidades embarcadas não usam o conjunto de comboios.
- A preparação do desembarque leva um quinto do tempo normal de preparação de invasão naval; depois, efeitos de funções e navios de apoio a alteram. Estado: Implementado, não testado.
- Salvar e carregar mantém as transferências, os exércitos e o vínculo divisão-força-tarefa.

### Sem navio anfíbio
Regras de script do submod (funcionam mesmo sem o plugin): um país sem navio de assalto anfíbio recebe uma penalidade de desembarque (rígida para o jogador, leve para a IA): "No Amphibious Ships". Um país da IA com navios anfíbios recebe um pequeno bônus: "Amphibious Assault Ships". (Esses textos ainda estão em inglês no arquivo em português.)

### Exemplo
Uma força-tarefa tem um navio com o módulo Assalto de Helicópteros de Desembarque em um casco de nível 3. Slots: Tropas 10+3 = 13, Aviação 10+2 = 12, Blindados / Pesado 6+2 = 8 no modo administrativo. No modo de assalto contam 75% desses slots. O arredondamento dos 75% não foi verificado.

## Dicas e erros comuns
Mensagens que o jogo mostra quando o embarque é recusado, e o que fazer:

| Mensagem | O que fazer |
|---|---|
| "A força-tarefa precisa estar atracada em um porto para embarcar divisões." | Leve a força-tarefa a um porto seu. |
| "Uma divisão selecionada não está em um porto." | Selecione só divisões que estão no porto da força-tarefa. |
| "Esta força-tarefa não possui navios anfíbios (operadores de helicópteros)." | Adicione um navio com casco de operador de helicópteros e módulo de convés anfíbio. |
| "Não há navios anfíbios livres (sem reserva de outra Unidade Expedicionária) nesta força-tarefa." | Os navios estão reservados para outra Unidade Expedicionária. |
| "... não tem função primária da Unidade Expedicionária definida (defina no Designer de Divisões)." | Defina uma função no Designer de Divisões. |
| "... não pertence a uma Unidade Expedicionária: forme uma com o botão da Unidade Expedicionária do seu exército antes de embarcar." | Forme uma Unidade Expedicionária a partir do exército. |
| "... não tem capacidade anfíbia (batalhão de linha não anfíbio)." | Mude o modelo ou use o modo administrativo. |
| "... excede o limite de largura para embarque de assalto" | Estreite a divisão ou pesquise uma tecnologia de barcaça mais alta. |
| "Não é possível misturar divisões de Unidades Expedicionárias diferentes na mesma força-tarefa." | Embarque uma Unidade Expedicionária por força-tarefa. |
| "Embarque de Blindados exige ao menos um navio com Doca Alagável." / "... com Convés de Veículos." | Adicione um navio com esses conveses (não o Assalto de Helicópteros Multifuncional). |
| "Embarque de Aviação exige ao menos um navio com Convés de Voo." | Adicione um navio com convés de voo (não o Navio de Desembarque Doca). |
| "Capacidade de Blindados / Doca Alagável insuficiente nesta força-tarefa." / "Capacidade de Aviação / Convés de Voo insuficiente nesta força-tarefa." / "Capacidade de Tropas insuficiente nesta força-tarefa." / "Capacidade de Tropas e Aviação insuficiente para a força de Incursão." | Adicione navios ou embarque menos divisões. |

A recusa aparece com o título "Embarque recusado — nenhuma divisão embarcou:" (ou "Nem todas as divisões embarcaram:") e, para capacidade, as linhas "Necessário" e "Disponível". Estado dessas mensagens na tela: Implementado, não testado.

## Ainda não ativo / limites conhecidos
- Combate no desembarque contra defensores, os efeitos dos eventos `on_naval_invasion` e o porto flutuante em um desembarque do plugin não foram testados.
- O vínculo das asas aéreas dos navios com o exército está desligado (simulação) por padrão. Estado: Implementado, não testado.
- Não é seguro em multiplayer.
- Os textos dos botões Embark e Land e suas dicas não estão traduzidos no arquivo de localização em português.

## Comandos de console
Digite no console do jogo.

| Comando | O que faz | Estado |
|---|---|---|
| `mk_embark` | Embarca as divisões selecionadas em uma força-tarefa anfíbia no mesmo porto. | Implementado, não testado |
| `mk_disembark` | Desembarca as divisões embarcadas selecionadas (ou as da força-tarefa selecionada) em um porto seu. | Implementado, não testado |
| `mk_land <id da província>` | Desembarca as divisões embarcadas selecionadas nessa província (só território próprio ou em guerra; instantâneo, com penalidade de organização). | Testado no jogo (laboratório) |
| `mk_embark_admin [0\|1]` | Liga ou define o modo administrativo: 1 = 100% dos slots, aceita acima da largura; 0 = assalto, 75%. | Implementado, não testado |
| `mk_amph` | Relatório: forças-tarefa anfíbias com a capacidade dos módulos e a força embarcada. | Implementado, não testado |
| `mk_meu_ships` | Slots por tipo (tropas, aviação, pesado com doca alagável) das suas forças-tarefa anfíbias, a partir dos projetos reais dos navios. | Testado no jogo (antes das últimas edições) |
| `mk_meu_arg <id do grupo>` | Informa se a Unidade Expedicionária cabe na sua primeira força-tarefa anfíbia no modo assalto (75%). | Implementado, não testado |
| `mk_meu_arg_admin <id do grupo>` | A mesma verificação no modo administrativo (100%). | Implementado, não testado |
| `mk_meu_arg_reserve <id do grupo>` | Reserva os navios anfíbios da sua primeira força-tarefa anfíbia para essa Unidade Expedicionária. | Implementado, não testado |
| `mk_meu_arg_release <id do grupo>` | Libera os navios reservados. | Implementado, não testado |
| `mk_adopt` | Reparo: vincula as divisões selecionadas que estão em transferência naval à força-tarefa selecionada (depois de carregar um save antigo). | Testado no jogo |
| `mk_wings <0\|1\|2>` | Asas aéreas dos navios da força-tarefa e do seu exército: 0 desligado, 1 simulação (padrão), 2 anexa ou solta as asas. | Implementado, não testado |
