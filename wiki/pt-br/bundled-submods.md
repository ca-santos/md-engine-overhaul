# Submods integrados e `submods.conf`

Cinco pacotes de submods selecionados dentro de `md-expansion/addon/` são montados automaticamente na inicialização pelo `submod-loader` e configurados em `submods.conf`—sem precisar criar arquivos `.mod` extras em `~/Documents`.

**Estado:**
- **Testado no jogo:** montagem automática dos 5 addons na inicialização, verificação limpa de `setup.log` / `error.log` e carregamento das novas companhias (`Extra_companies.txt` e `New_land_units.txt`) com localização em inglês.
- **Implementado, não testado:** verificação interativa de todos os novos modos de mapa, decisões, interações de estado, gatilhos de medalhas, modelos 3D de esquadrão/CH-47 e inspeção visual dos 8 ícones customizados no Designer de Divisões.

**Requisitos**
- Somente single player.
- `MD Expansion` ativo no playset depois de `Millennium Dawn: A Modern Day Mod`.

## Como configurar (`submods.conf`)
1. Abra `submods.conf` na pasta `hoi4-new-features/` em qualquer editor de texto.
2. Em `[submods]`, defina cada addon como `on` ou `off` (pastas não listadas ficam `on` por padrão).
3. Em cada seção `[<id-do-addon>]`, ajuste as opções de jogabilidade, interface ou gráficos desejadas (aplicadas apenas quando o addon estiver `on`). Também é possível adicionar linhas `NDefines.Grupo.CHAVE = valor` diretamente em qualquer seção.
4. Salve `submods.conf` e reinicie o jogo para aplicar as mudanças (funciona tanto em `./hoi4nf run --yes` quanto em `./hoi4nf run-prod --yes`).

## Addons incluídos

### 1. `md-new-companies` — Novas Companhias e Subunidades Expandidas
Reúne **Millennium Dawn New Companies**, **New Companies Expanded** e **8 companhias de apoio extras** adaptadas aos equipamentos e cascos do Millennium Dawn 2.0.3:
- **38+ companhias** de *New_land_units.txt* (`Arm_Air_assault_Bat`, engenharia, logística, artilharia, variantes mecanizadas/blindadas, etc.).
- **New Companies Expanded**: **218** unidades adicionais ausentes do MD base (`5` unidades completas: `Air_Transport_Bat`, `CTU_Police_Unit_Comp`, `Military_Police_Foot_Bat`, `Special_Police_Unit_Bat`, `Transport_Bat`, além de `213` variantes `smol_` / `XS_` / `Team_` de companhia, pelotão e equipe), `17` categorias, `9` arquivos de doutrina, `9` arquivos de tecnologia, incursões de drones/forças especiais sem conflito e modelos 3D de esquadrão/CH-47.
- **8 companhias extras** (`Extra_companies.txt`): Caminhão-Tanque de Combustível, Munição, Guerra Eletrônica, Purificação de Água (liberada por `infantry_weapons_1`), Descontaminação QBRN, Limpeza de Minas, Contra-Drone e Assuntos Civis.

### 2. `md-gameplay-tweaks` — Decisões, Conflitos de Fronteira, XP e Conversão de Equipamentos
Reúne **Ebbys Decisions**, **More Civilian Factories for Market**, **Linear XP Gain**, **NSB Border Conflicts** endurecido, **Ebby Tweaks** e **Recycle IT!**:
- **Ebbys Decisions**: 5 categorias de decisões (`investments`, `political_trade`, `army_trade`, `resources`, `ideology`).
- **NSB Border Conflicts endurecido**: decisões e eventos para jogador e IA com recargas (`365` dias IA / `180` jogador), contagem de escalada de `15` dias e exigências de paz, não ser súdito, `war_support > 0.25`, `stability > 0.25`, razão de força (`>= 1.1` ou `>= 2.0` contra facções) e opinião hostil (`< -25`, `< -40` IA, `< 0` jogador) ou reivindicações/núcleos.
- **Ebby Tweaks e Recycle IT!**: traços de líderes militares e navais sem exclusividade mútua, MIOs de mísseis e navais, correção de IA de porta-aviões e cadeias de conversão de equipamentos (`can_convert_from`) em **308** níveis de 12 arquivos do MD 2.0.3.

Configurações padrão de `[md-gameplay-tweaks]` em `submods.conf`:
<!-- fonte: submods.conf -->
| Chave | Padrão | O que controla |
|---|---|---|
| `NSB_border_conflicts` | `on` | Ativa (`on`) ou oculta/bloqueia (`off`) decisões de conflitos de fronteira NSB (`NSB_` / `NSBP_`). |
| `max_civ_factories_per_contract` | `15` | Máximo de fábricas civis por contrato no mercado internacional. |
| `linear_xp_gain` | `on` | `on` ativa ganho linear de XP para líderes; `off` restaura o decaimento não linear. |
| `max_army_experience` / `max_navy_experience` / `max_air_experience` | `9999` | Teto de Experiência Terrestre, Naval e Aérea armazenada. |
| `base_max_command_power` | `5000` | Teto base máximo de Poder de Comando. |
| `base_factory_max_efficiency_factor` | `75` | Teto base de eficiência máxima de produção das fábricas (`%`). |
| `carrier_stack_penalty` | `6` | Número de porta-aviões em batalha naval antes da penalidade de excesso. |
| `carrier_taskforce_max_carrier_count` | `5` | Máximo de porta-aviões por força-tarefa (jogador e IA). |

### 3. `md-qol-ui` — Map Modes+, Dispensar Líderes, Interações de Estado e Medalhas
Reúne quatro pacotes de qualidade de vida adaptados para o MD 2.0.3 (preservando a janela de exércitos da Unidade Expedicionária):
- **Map Modes+**: modos de mapa extras com localização em vários idiomas.
- **Dismiss Leaders**: botões na interface para dispensar generais e almirantes indesejados.
- **State Interactions**: painel de interações de estado adaptado para `infantry_weapons_type` do MD.
- **Medals For Everyone**: libera medalhas de unidade globalmente para todos os países do MD 2.0.3.

Configurações padrão de `[md-qol-ui]` em `submods.conf`:
<!-- fonte: submods.conf -->
| Chave | Padrão | O que controla |
|---|---|---|
| `medals_vps_for_history_entry` | `1` | Pontos de Vitória mínimos na província para uma divisão registrar histórico elegível a medalha. |
| `medals_max_entry_elision_count` | `1` | Máximo de entradas de histórico agrupadas no registro de medalhas da divisão. |

### 4. `md-performance` — FPS Map, Cortes Gráficos e Fusão/Remoção de Regiões
Reúne **FPS Map** (`6` shaders de mapa, `17` arquivos de partículas, setas de mapa, bordas, cubemap `4×4` de reflexão, `78` ícones—preservando os botões modernos do MD), **cortes gráficos de distância do Ebby** e **regras de jogo para fusão/remoção de regiões** (`ZZZ` como tag neutra absorvedora).

Configurações padrão de `[md-performance]` em `submods.conf`:
<!-- fonte: submods.conf -->
| Chave | Padrão | O que controla |
|---|---|---|
| `bloom` | `off` | `off` desativa pós-processamento de bloom para ganhar FPS; `on` restaura o padrão. |
| `draw_fow_cutoff` | `0` | Distância de câmera para renderizar névoa de guerra (`0` desativa a renderização). |
| `draw_shadows_cutoff` | `120` | Distância máxima de câmera para sombras de mapa e unidades. |
| `weather_distance_cutoff` | `300` | Distância máxima de câmera para efeitos de partículas climáticas. |
| `units_icons_distance_cutoff` | `450` | Distância de zoom além da qual contadores de unidade somem. |
| `map_buildings_shrink_distance` | `120` | Distância de câmera em que construções 3D no mapa encolhem/somem. |
| `draw_map_objects_cutoff` | `550` | Distância máxima de câmera para objetos 3D do mapa. |

### 5. `alternative-base-icons` — Ícones Alternativos e Coloridos
Pacote gráfico unificado que reúne **Alternative Air/Naval Base Icons + Fix**, **Coloured Ship Icons** (fundos coloridos nos contadores navais pequenos), **Coloured Air Force** (expandido para todos os `48` quadros de alas aéreas do MD 2.0.3) e **Coloured Theater Alert Icons**.

## Dicas e erros comuns
- Alterações em `submods.conf` só são lidas na inicialização do jogo—reinicie o jogo após editar.
- Se aparecer uma única linha `Parent window for state_interactions_transfer_tool_gui is not found` no `error.log` antes de abrir a ferramenta de interações de estado, ela é inofensiva e some ao abrir o painel.

## Ainda não ativo / limites conhecidos
- A renderização visual dos 8 ícones de companhias extras, da faixa aérea de 48 quadros e das decisões/modos de mapa interativos ainda não foi conferida ponta a ponta em campanha jogada.
- Somente single player.
