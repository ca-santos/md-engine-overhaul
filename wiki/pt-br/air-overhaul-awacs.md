# AWACS Stand-off (`air-overhaul`)

Aeronaves AWACS operam em alas de 1 avião que orbitam em segurança no espaço aéreo vizinho sem contestação, projetando superioridade aérea, reconhecimento e visibilidade de radar no mapa sobre a região-alvo sem entrar em combate direto contra caças inimigos, salvo quando todas as órbitas disponíveis forem contestadas.

**Estado:**
- **Testado no jogo:** tamanho de ala de 1 avião (`large_awacs`), custo de produção 6×, bônus de superioridade aérea 6×, escala suave de eficiência até 20%, escala por cobertura parcial de radar, seleção automática de órbita stand-off (`BRA` -> `VEN`, `USA` -> `Cuba`, `CHI` -> `Taiwan Strait`), evasão dinâmica de órbita quando caças inimigos contestam a região, interceptação aérea real quando todas as órbitas ao alcance estão contestadas, visibilidade de radar aerotransportado no mapa em paz e guerra, e linha de base inativa (`NF_DEACTIVATE=air-overhaul`).
- **Implementado, não testado:** OOBs iniciais da campanha de 2000 em execução ao vivo, AWACS embarcado (`cv_med_awacs`) em combate naval e leitura da tela de inteligência para o multiplicador 6× de reconhecimento.

**Requisitos**
- Somente single player.
- `MD Expansion` ativo no playset depois de `Millennium Dawn: A Modern Day Mod`.
- Uma ala aérea de AWACS (`large_awacs` ou embarcada `cv_med_awacs`) designada para uma região estratégica alvo.

## Como usar
1. Projete ou posicione uma ala de AWACS (`large_awacs` em bases aéreas terrestres, ou `cv_med_awacs` em porta-aviões). Cada ala tem **1 aeronave**.
2. Designe a ala para a região estratégica alvo (missão de reconhecimento ou patrulha naval) normalmente.
3. Não é preciso microgerenciar onde o AWACS orbita: o plugin escolhe a região alcançável mais segura dentro do alcance do radar e projeta os bônus e a detecção para a região-alvo.
4. Mantenha o AWACS acima de `20%` de eficiência de missão para que continue ativo; se caças inimigos entrarem na órbita atual, ele muda automaticamente para outra órbita segura, se houver.

## Como funciona

### Alas de 1 aeronave, custo e OOBs de 2000
<!-- fonte: docs/air-overhaul-awacs.md e plugins/air-overhaul/data/balance.json -->
- Tanto `large_awacs` quanto `cv_med_awacs` têm tamanho de ala **1** (`land_air_wing_size = 1`, `carrier_air_wing_size = 1`).
- No início de 2000, as 45 alas originais de AWACS multi-avião são divididas em **302** alas de 1 aeronave (`196` terrestres + `106` embarcadas/batedoras), mantendo idêntico o total de aeronaves de cada país.
- Os módulos de radar AWACS (`weap_buff_awacs_1..5`) custam cerca de **6×** o IC do Millennium Dawn base e incluem `night_penalty = -1.0`:

| Nível do módulo de radar | Custo em IC do módulo | Alcance do radar (km) |
|---|---|---|
| Nível 1 (`weap_buff_awacs_1`) | `1055` | `500` |
| Nível 2 (`weap_buff_awacs_2`) | `1345` | `750` |
| Nível 3 (`weap_buff_awacs_3`) | `1675` | `1000` |
| Nível 4 (`weap_buff_awacs_4`) | `2065` | `1250` |
| Nível 5 (`weap_buff_awacs_5`) | `2485` | `1500` |

Equipamentos AWACS sem BBA (`awacs_equipment_1` / `awacs_equipment_2`) usam `500 km` e `750 km` de alcance de radar.

### Bônus e eficiência de missão
- Cada ala AWACS ativa entrega **6×** superioridade aérea (`air_superiority_multiplier = 6.0`) e **6×** inteligência de reconhecimento (`recon_intel_multiplier = 6.0`) em relação a uma única aeronave base.
- Uma ala de 1 aeronave continua voando até **20% de eficiência de missão** (`min_efficiency = 0.20`), em vez de cair para 0 abaixo de 50%. Tanto a superioridade aérea quanto o reconhecimento escalam proporcionalmente à eficiência e à cobertura do radar.

### Órbita stand-off, cobertura e combate
- A partir da região-alvo `R_target`, o plugin escolhe a melhor região alcançável `R_orbit` dentro do alcance do radar, priorizando:
  1. Ausência de atividade aérea inimiga na região de órbita.
  2. Controle territorial: território próprio > aliado > mar/misto > inimigo.
  3. Cobertura total do radar sobre `R_target` (cobertura parcial escala os bônus proporcionalmente até o piso de **25%**).
  4. Maior distância stand-off até o alvo.
- **Isolamento de combate:** o combate aéreo é avaliado apenas em `R_orbit`, não em `R_target`. Enquanto não houver atividade aérea inimiga em `R_orbit`, o AWACS não sofre combate. Se caças inimigos contestarem `R_orbit`, ele muda para outra órbita segura; se todas as órbitas ao alcance estiverem contestadas, pode ser interceptado e abatido normalmente.

### Visibilidade de radar aerotransportado no mapa
- Enquanto uma ala AWACS está em voo ativo, projeta **200** de inteligência de névoa de guerra (`radar_fog_intel = 200`) sobre as províncias terrestres cobertas em `R_target`, revelando unidades no mapa igualmente em tempo de paz e em guerra.

## Dicas e erros comuns
- Verifique o nível do módulo de radar no designer de aeronaves: um radar nível 1 (`500 km`) exige uma órbita bem mais próxima do alvo do que um nível 4 (`1250 km`) ou nível 5 (`1500 km`).
- Enviar um AWACS para uma frente sem região vizinha segura dentro do alcance do radar obriga a aeronave a orbitar em espaço aéreo contestado, onde caças inimigos podem derrubá-la.
- Como cada AWACS é uma ala de 1 avião com custo acima de `1000` IC, a perda pesa na produção: mantenha o radar atualizado e evite operar sem cobertura de caças em teatros cercados.

## Ainda não ativo / limites conhecidos
- Início novo em 2000 ao vivo, AWACS embarcado em combate naval e a leitura na tela de inteligência do multiplicador 6× de reconhecimento ainda não foram verificados separadamente em jogo.
- Somente single player.

## Comandos de console
| Comando | O que faz | Estado |
|---|---|---|
| `mk_air_overhaul` | Mostra o estado de `air-overhaul`, os parâmetros carregados de `balance.json`, alcances de radar e órbitas AWACS ativas. | Implementado, não testado |
