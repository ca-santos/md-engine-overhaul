# Unidade Expedicionária (UEx)

Uma Unidade Expedicionária é um grupo de divisões com funções diferentes (infantaria, blindados, aviação etc.) formado a partir de um exército, que embarca junto em uma força-tarefa anfíbia e recebe bônus e penalidades das suas funções e dos seus navios de apoio.

**Estado:** Testado no jogo (dono do projeto, 26/11/2026): formar e desfazer uma Unidade Expedicionária com o botão do cabeçalho do exército, o painel de funções e os menus de função no Designer de Divisões, a liberação de funções e a exibição de funções bloqueadas. Implementado, não testado: a doutrina padrão ao formar (diferente da genérica), os efeitos de combate, os números de vantagens e desvantagens das funções, as novas dicas de efeitos das funções, os efeitos de preparação e organização do desembarque, o desgaste de sustentação no mar, as dicas das tecnologias de barcaça. A atualização da coesão e os efeitos nas estatísticas estão Implementados, vistos só no log do jogo.

**Requisitos**
- Somente single player.
- Submod `MD Expansion` ativo no playset.
- Divisões com função definida no Designer de Divisões, e a função liberada por uma tecnologia de barcaça de desembarque (ou pela doutrina do seu país).

## Como usar

### 1. Definir as funções no Designer de Divisões
1. Abra o Designer de Divisões e selecione um modelo. Salve-o primeiro: "Salve o modelo primeiro: as funções pertencem a um modelo salvo."
2. No painel da Unidade Expedicionária, abra o menu da função primária (marcador "Prim.") e escolha uma função. Abra o menu da função secundária ("Sec.") para uma segunda função opcional. "Limpar papel" remove uma função.
3. O painel também mostra: "Assalto anfíbio: Capaz" ou "Não anfíbia"; a largura contra o limite das barcaças ("Embarque de assalto OK", "Acima do limite: só transporte normal", "Nível 0: sem embarque de assalto"); e a composição por função.
4. Um cartão de função bloqueado fica cinza com "Bloqueado: tecnologia de barcaça de desembarque nível N". Funções que o modelo não cumpre aparecem em amarelo com o motivo; ainda é possível salvar.

As funções pertencem ao modelo, não à divisão. A função é lida dos batalhões do modelo (veja "Quais batalhões dão cada função").

### 2. Formar a Unidade Expedicionária
1. Abra a lista de exércitos. No cabeçalho de um exército, clique no botão quadrado com a imagem de um navio (ao lado do botão de selecionar tudo; sigla **UEx**).
2. Todas as divisões desse exército formam a Unidade Expedicionária, e o próprio exército passa a ser ela. A placa do botão fica verde.
3. Passe o mouse no botão: "Clique para formar uma Unidade Expedicionária com as divisões deste exército. As funções vêm dos modelos (Division Designer)." A dica também mostra o ajuste à doutrina (funções exigidas preenchidas ou faltando).
4. Uma divisão sem função, ou só com função bloqueada, não entra; o motivo é mostrado.

### 3. Desfazer
Clique no mesmo botão: "Clique para desfazer o grupo (as divisões continuam neste exército)."

### 4. Embarcar
Embarque as divisões em uma força-tarefa anfíbia como descrito em [Operações anfíbias](amphibious-operations.md). Divisões de Unidades Expedicionárias diferentes não podem dividir uma força-tarefa.

## Como funciona

### Funções e quando são liberadas
As funções são liberadas pelas tecnologias de barcaça de desembarque. Um país com doutrina própria abaixo (USA, ENG, BRA, SOV, CHI) já tem as funções dessa doutrina desde o início.

### Nível da tecnologia de barcaça

| Nível da tecnologia de barcaça | Limite de largura de assalto | Libera |
|---|---|---|
| 1 | 8 | Comando, Infantaria |
| 2 | 12 | Fogos, Logística |
| 3 | 18 | Blindados |
| 4 | 24 | Aviação, Incursão |
| 5-10 | 36 | - |

Funções: Comando, Infantaria, Blindados, Fogos, Aviação, Logística, Incursão.

### Quais batalhões dão cada função
<!-- fonte: meu_config.json subunits (role_tags) e roles (kind, min_ratio, min_units) -->
- Infantaria exige que ao menos 60% do modelo seja de batalhões de infantaria; Blindados e Incursão exigem ao menos 50% de batalhões blindados ou de incursão. Comando, Fogos, Aviação e Logística exigem ao menos um batalhão ou companhia desse tipo.
- Exemplos: batalhões de fuzileiros e de infantaria dão Infantaria; batalhões mecanizados e blindados dão Blindados; artilharia, artilharia de foguetes e antiaérea dão Fogos; helicópteros de ataque e assalto aéreo dão Aviação; companhias de engenharia, manutenção e apoio dão Logística; companhias de quartel-general dão Comando; comandos, rangers, forças especiais e infantaria aérea leve dão Incursão.

### Doutrinas (receitas)
Uma doutrina é um modelo pronto. Ela lista as funções que a unidade precisa ("exigidas") e as bem-vindas ("opcionais"). Não é um filtro: uma divisão com outra função entra mesmo assim, como extra. Ao formar uma unidade, usa-se a doutrina do seu país se ele tiver uma; senão, a genérica Amphibious Task Group.

### Doutrina

| Doutrina | Papéis exigidos | Papéis opcionais |
|---|---|---|
| MEU (USMC) (USA) | Aviação, Infantaria, Blindados | Incursão, Fogos |
| 3 Commando Brigade (ENG) | Infantaria, Fogos, Aviação, Logística | Comando |
| Amphibious Task Group (Brazil) (BRA) | Comando, Infantaria, Logística | Aviação |
| Naval Infantry Assault Group (SOV) | Infantaria, Blindados, Fogos | Aviação |
| PLANMC Amphibious Group (CHI) | Infantaria, Blindados, Fogos | Aviação |
| Amphibious Task Group (DEFAULT) | Infantaria, Logística | - |

### Efeitos das funções
Uma função dá seus efeitos "enquanto presente" enquanto uma divisão com essa função tiver ao menos 50% de força. A função primária conta inteira, a secundária conta metade, e divisões extras da mesma função somam 35% cada (até três divisões). Uma função que a doutrina exige e que ninguém cumpre aplica a coluna "se exigido e ausente".

A coesão escala os benefícios e as desvantagens das funções (com 50% de coesão tudo vale metade). Enquanto a doutrina está incompleta, só os benefícios caem pela metade; as penalidades de função ausente não são escaladas. Divisões com menos de 50% de força não contam. Os valores são pequenos de propósito: o maior valor de uma função sozinha é +6,5%.

### Efeitos

| Papel | Enquanto presente | Se exigido e ausente |
|---|---|---|
| Comando | -1% Ataque suave, +1% Defesa, -1% Velocidade de movimento, -4% Tempo de preparação do desembarque, +10% Ganho de coesão | +4% Tempo de preparação do desembarque, +20% Perda de coesão |
| Infantaria | +5.5% Ataque suave, -3% Ataque duro, +3% Defesa, -1% Rompimento, +4% Defesa na cabeça de praia, +2% Recuperação de organização | -4% Defesa |
| Blindados | -1.5% Ataque suave, +6.5% Ataque duro, -1% Defesa, +5.5% Rompimento, +2% Velocidade de movimento, +4% Consumo de suprimento, +2% Tempo de preparação do desembarque | -3% Ataque duro |
| Fogos | +4% Ataque suave, -1.5% Defesa, -1.5% Velocidade de movimento, +4% Ataque logo após o desembarque, +1.5% Consumo de suprimento | -4% Ataque logo após o desembarque |
| Aviação | +5% Ataque duro, +2% Defesa, +1% Consumo de suprimento, -0.5 d Sustentação no mar | -1.5% Defesa |
| Logística | -1% Ataque suave, -1% Ataque duro, -1% Rompimento, -5% Consumo de suprimento, +4% Recuperação de organização, +4% Organização mantida ao desembarcar, +3 d Sustentação no mar | +6% Consumo de suprimento, -4 d Sustentação no mar |
| Incursão | +2.5% Ataque suave, -2.5% Ataque duro, -2.5% Defesa, +2.5% Velocidade de movimento, +5% Ataque logo após o desembarque, -6% Tempo de preparação do desembarque | +4% Tempo de preparação do desembarque |

Todos os efeitos da tabela são aplicados pelo plugin. Ataque suave, Ataque duro, Rompimento, Velocidade de movimento e Consumo de suprimento mudam as estatísticas da divisão (o jogo as recalcula de tempos em tempos, então a mudança pode aparecer um pouco depois); Recuperação de organização muda a organização que a divisão recupera a cada tick; Ataque logo após o desembarque dura 48 horas e Defesa na cabeça de praia 72 horas; Ganho de coesão e Perda de coesão mudam a velocidade da coesão da unidade (veja Coesão). Estado: Implementado; o cálculo foi visto no log do jogo, o resultado em uma batalha ganha ou perdida não foi medido.

### Coesão
Cada unidade tem uma coesão de 0 a 100 (começa em 100). Uma vez por hora de jogo o plugin mede a distância da divisão mais distante até o ponto de âncora da unidade e atualiza a coesão. A âncora é a posição da força-tarefa que carrega a unidade; se ninguém estiver embarcado, a divisão com a função Comando; se não houver, a divisão mais central.
- Até 50 km da âncora: +6 por dia.
- De 50 a 150 km: sem mudança.
- Mais de 150 km: após 3 dias de tolerância, -8 por dia (x1,5 quando nenhuma divisão tem a função Comando).
- A função Comando soma +10% ao ganho; um Comando exigido e ausente soma +20% à perda.
- Uma divisão desligada ou movida pelo jogador para outro exército sai da unidade e custa 15 de coesão à unidade (ajustado pela função que ela ocupava).
Estado: Implementado; a atualização roda e a distância foi lida no jogo, a escala em quilômetros é uma estimativa e a perda ao longo dos dias não foi observada.

### Navios de apoio
Os navios de apoio da força-tarefa não são slots. Eles somam os efeitos abaixo, por navio, até o número máximo de navios; um nível mais alto conta mais. Sem uma divisão de Logística na unidade, o efeito deles cai pela metade. O equipamento é liberado pela primeira tecnologia de barcaça.

### Navio de apoio

| Navio de apoio | Por navio | Máx. de navios |
|---|---|---|
| Navios de apoio | -2% Consumo de suprimento, +1.5 d Sustentação no mar | 4 |
| Navios de reparo | +3% Recuperação de organização, +4% Recuperação de organização embarcada (por dia) | 3 |
| Portos flutuantes | -5% Tempo de preparação do desembarque, +8% Organização mantida ao desembarcar | 2 |

Cada tier acima de 1 soma: +50%

### Exemplo
Doutrina Amphibious Task Group (Brazil): exige Comando, Infantaria, Logística. A unidade tem uma divisão de cada, coesão total e dois navios de apoio (nível 1) na força-tarefa.
- A doutrina está completa, então os benefícios não caem pela metade.
- Comando: -4% Tempo de preparação do desembarque. Infantaria: +3% Defesa e +4% Defesa na cabeça de praia. Logística: +4% Organização mantida ao desembarcar e +3 d Sustentação no mar.
- Dois navios de apoio: +3 d Sustentação no mar. A sustentação é a base de 15 dias mais 3 mais 3, ou seja, 21 dias. Depois disso, divisões embarcadas perdem 8% da organização máxima por dia.
- Sem a divisão de Comando: Comando é exigido mas ausente, então o Tempo de preparação do desembarque fica +4% (sem redução) e os benefícios caem pela metade: +1,5% Defesa, +2% Defesa na cabeça de praia, +2% Organização mantida ao desembarcar, +1,5 d Sustentação no mar vindos da Logística.
Tudo isso: Implementado, não testado.

## Dicas e erros comuns
- O botão aparece só para exércitos comuns do seu país. Se a dica diz "Nenhum exército encontrado para este cabeçalho." o cabeçalho não tem exército utilizável.
- Cartão de função cinza: confira o nível da tecnologia de barcaça no cartão ou a doutrina do seu país.
- A dica da unidade diz "Funções faltando": adicione uma divisão com uma função que a doutrina exige.
- Formar não limita o número de divisões; os navios limitam o que pode embarcar.

## Ainda não ativo / limites conhecidos
- Nenhum efeito está marcado como "(ainda não ativo)", mas nenhum dos novos foi medido em batalha.
- O equilíbrio das funções será ajustado de novo. A doutrina Amphibious Task Group (Infantaria + Logística) fica quase neutra em combate.
- A doutrina em si não dá bônus: os números vêm só das funções das divisões e dos navios de apoio.
- Um ícone único no mapa para a unidade no mar ainda não existe.
- A IA não escolhe funções.

## Comandos de console
| Comando | O que faz | Estado |
|---|---|---|
| `mk_meu_form [receita]` | Forma um grupo com as divisões selecionadas; receitas: DEFAULT USA ENG BRA SOV CHI (as funções são lidas dos modelos). | Testado no jogo (laboratório) |
| `mk_meu_detach` | Separa as divisões selecionadas do grupo (cada uma vai para o seu exército; o grupo perde coesão). | Testado no jogo (laboratório) |
| `mk_meu_disband <id do grupo>` | Desfaz um grupo (as divisões continuam no exército). | Testado no jogo (laboratório) |
| `mk_meu_list` | Lista os grupos, seus membros e o ajuste à doutrina. | Testado no jogo (laboratório) |
| `mk_meu_eval` | Avalia todos os seus modelos de divisão quanto a funções, capacidade anfíbia e limite de largura. | Implementado, não testado |
| `mk_meu_config [reload]` | Recarrega ou inspeciona o arquivo de configuração. | Implementado, não testado |
