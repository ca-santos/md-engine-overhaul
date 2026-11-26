# Designer de navios: módulos de convés anfíbios e tecnologias de barcaça

Navios anfíbios são cascos de operador de helicópteros com um módulo de convés anfíbio. O módulo define quantas divisões de cada tipo o navio carrega; as tecnologias de barcaça de desembarque definem a largura máxima de uma divisão em assalto e quais funções da Unidade Expedicionária você pode usar.

**Estado:** Testado no jogo (dono do projeto, 26/11/2026): os módulos de convés anfíbios no designer de navios e o texto de slots. Implementado, não testado: os dois módulos mais novos (Navio de Desembarque Doca e Navio de Assalto Anfíbio de Transição) com as tecnologias que os liberam, e as dicas de tecnologia que mostram o limite de largura de assalto e as funções liberadas.

**Requisitos**
- Millennium Dawn com o submod `MD Expansion` ativo (módulos, tecnologias e textos vêm do submod). As regras de embarque precisam do plugin nativo e de single player; veja [Operações anfíbias](amphibious-operations.md).
- Um casco de porta-helicópteros (Casco de Porta Helicópteros de 1970 a 2075, níveis 1 a 6).

## Como usar
1. Pesquise Engenharia de Porta-Aviões. Ela libera os três primeiros módulos de convés (Doca de Transporte Anfíbio, Assalto de Helicópteros Multifuncional, Assalto de Helicópteros de Desembarque).
2. Abra o designer de navios, escolha um casco de porta-helicópteros e coloque um módulo de convés no slot da categoria de conveses de voo leves. Passe o mouse no módulo: o texto lista a Capacidade Expedicionária em slots de largura de combate (Tropas, Aviação, Blindados / Pesado), os conveses (Doca Alagável, Convés de Veículos, Convés de Voo) e a linha "Modo Assalto usa 75% dos slots do navio; Administrativo usa 100%. Cascos de operador de helicópteros somam bônus por geração."
3. Para o Navio de Desembarque Doca, o país recebe a tecnologia "Configuração de Navio de Desembarque Doca" automaticamente quando tem Engenharia de Porta-Aviões. Para o módulo Navio de Assalto Anfíbio de Transição, o país recebe "Configuração de Assalto Anfíbio de Transição" quando tem Engenharia de Porta-Aviões e Engenharia de Transporte de Helicópteros Aprimorada. Você não pesquisa essas duas: o jogo as concede no início, quando uma pesquisa termina e toda semana.
4. Construa o navio e coloque-o em uma força-tarefa. O painel da força-tarefa e a dica do navio mostram a capacidade ("Capacidade Expedicionária do Navio": Tropas, Aviação, Blindados / Pesado, Conveses).

## Como funciona

### Módulos de convés
Os slots são pontos de largura de combate. O embarque de assalto usa 75%, o administrativo 100%. O nível do casco soma mais (tabela em [Operações anfíbias](amphibious-operations.md)).

### Módulo do slot Battery

| Módulo do slot Battery | Tropas | Aviação | Blindados / Pesado | Doca alagável | Convés de voo |
|---|---|---|---|---|---|
| Doca de Transporte Anfíbio | 8 | 2 | 8 | sim | sim |
| Assalto de Helicópteros Multifuncional | 8 | 8 | 2 | não | sim |
| Assalto de Helicópteros de Desembarque | 10 | 10 | 6 | sim | sim |
| Advanced Helicopter Assault | 10 | 8 | 8 | sim | sim |
| Hyper Advanced Helicopter Assault | 12 | 12 | 8 | sim | sim |
| Navio de Desembarque Doca | 6 | 0 | 12 | sim | não |
| Navio de Assalto Anfíbio de Transição | 9 | 6 | 5 | sim | sim |

- Doca Alagável e Convés de Veículos são necessários para embarcar Blindados. Convés de Voo é necessário para embarcar Aviação. O Assalto de Helicópteros Multifuncional não tem doca alagável (sem Blindados); o Navio de Desembarque Doca não tem convés de voo (sem Aviação).
- Todo módulo de convés de voo tem tamanho de convés ao menos 1; o Navio de Desembarque Doca não tem convés.
- Os cinco primeiros módulos são do Millennium Dawn. A tecnologia que libera os dois últimos (Advanced Helicopter Assault, Hyper Advanced Helicopter Assault) não foi encontrada nos arquivos de dados lidos.

### Tecnologias de barcaça de desembarque
Cada tecnologia de barcaça aumenta o limite de largura de assalto e algumas liberam funções da Unidade Expedicionária. A dica da tecnologia mostra "Limite de largura de assalto expedicionário" e "Libera função expedicionária: <função>" entre os atributos, e a seção "Assalto Anfíbio Expedicionário" na descrição.

### Nível da tecnologia de barcaça

| Nível da tecnologia de barcaça | Limite de largura de assalto | Libera |
|---|---|---|
| 1 | 8 | Comando, Infantaria |
| 2 | 12 | Fogos, Logística |
| 3 | 18 | Blindados |
| 4 | 24 | Aviação, Incursão |
| 5-10 | 36 | - |

Tecnologias: Landing Craft (nível 1), Amphibious Assault Ship (2), Air-Cushioned Landing Craft (3), Modern Landing Craft (4), Specialized Protective Equipment (5) e os níveis 6 a 10 (sem funções novas; o limite continua 36). A primeira também libera o equipamento de apoio (Support Ship, Repair Ship, Modular Causeway System) usado pela Unidade Expedicionária. Esses nomes aparecem em inglês no jogo em português, até onde os arquivos de localização mostram.

### Sem navios anfíbios
Um país sem navio operador de helicópteros recebe uma penalidade de desembarque ("No Amphibious Ships") pelos scripts do submod.

## Dicas e erros comuns
- Falta um módulo no designer: confira se pesquisou Engenharia de Porta-Aviões (e Engenharia de Transporte de Helicópteros Aprimorada para o módulo de Transição) e se o casco é de porta-helicópteros.
- Blindados não embarcam: use um módulo com Doca Alagável e Convés de Veículos.
- Uma divisão está "Acima do limite": pesquise a próxima tecnologia de barcaça.

## Ainda não ativo / limites conhecidos
- Os números do texto do módulo e os slots do plugin vêm do mesmo arquivo de dados; se editar um, edite o outro.

## Comandos de console
`mk_amph` e `mk_meu_ships` informam a capacidade das suas forças-tarefa; veja [Operações anfíbias](amphibious-operations.md).
