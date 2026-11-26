# Guia Completo de Divisões, Templates, Stats e Equipamentos do Millennium Dawn (HOI4)

> **Mod:** Millennium Dawn: Modern Day (v2.0.3)  
> **Compatibilidade de Jogo:** Hearts of Iron IV v1.19.*  
> **Data de Análise:** Novembro de 2026  

---

## Sumário Executivo

Este documento apresenta a análise exaustiva e estruturada de **todas as subunidades (batalhões e companhias de suporte)** e de **todos os templates de divisão pré-configurados** (doutrina padrão da IA, regras avançadas *God of War* e templates históricos das principais nações) do mod **Millennium Dawn: Modern Day**.

No Millennium Dawn, o sistema de divisão terrestre difere fundamentalmente do jogo base (*Vanilla*) de Hearts of Iron IV:

1. **Arquitetura de Três Camadas**: O mod utiliza três tipos distintos de unidades para formar uma divisão: **Regimentos de Combate** (`regiments`), **Suporte Regimental** (`regimental_support` - exclusivo do MD) e **Suporte Divisional** (`support`).
2. **Cadeia de Equipamentos Moderna**: Os batalhões não utilizam apenas 'equipamento de infantaria' genérico. Cada unidade requer uma combinação específica de armas leves, mísseis antitanque (ATGM), mísseis antiaéreos portáteis (MANPADS), blindados de transporte (APC), blindados de combate (IFV), tanques de combate principal (MBT), helicópteros, caminhões táticos pesados e sistemas digitais de Comando e Controle (C&C).
3. **Largura de Combate e Organização**: As larguras de combate são calibradas para a guerra de manobra contemporânea (frentes de 3 a 4 por batalhão de infantaria, 4 a 5 por blindados/artilharia, e 0 a 1 para suportes regimentais/divisionais).

---

## 1. Dicionário de Equivalência de Equipamentos do Millennium Dawn

Abaixo está a tabela de tradução e correspondência técnica entre o código interno do mod, a nomenclatura oficial e a função militar correspondente no campo de batalha:

| ID Técnico Interno | Nome em Português (PT-BR) | Categoria Real / Exemplos | Descrição Operacional |
| :--- | :--- | :--- | :--- |
| `HACS_0` | **Armadura Exoesqueleto HACS Mk I** | HACS Exo-Armor Mk I | Exoesqueleto tático experimental. |
| `HACS_1` | **Armadura Exoesqueleto HACS Mk II** | HACS Exo-Armor Mk II | Exoesqueleto avançado. |
| `HACS_2` | **Armadura Exoesqueleto HACS Mk III** | HACS Exo-Armor Mk III | Exoesqueleto de última geração. |
| `infantry_weapons_type` | **Armas Leves (Small Arms / Fuzis de Assalto)** | Small Arms | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| `medium_tank_artillery_chassis` | **Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S)** | Self-Propelled Gun (SPG) | Obuseiros de 155mm/152mm montados sobre chassis blindados autopropulsados. |
| `artillery_equipment` | **Artilharia Rebocada (Towed Howitzers / M777 / D-30)** | Towed Artillery | Obuseiros de campanha de 105mm/155mm rebocados por caminhões ou utilitários. |
| `super_heavy_tank_artillery_chassis` | **Artilharia Superpesada Autopropulsada** | Super Heavy SP Artillery | Canhões e obuseiros autopropulsados de calibres extremos. |
| `medium_tank_amphibious_chassis` | **Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)** | Armored Personnel Carrier (APC) | Blindados com rodas ou lagartas para transporte protegido de esquadras de infantaria. |
| `medium_tank_chassis` | **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | Main Battle Tank (MBT) | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| `medium_tank_destroyer_chassis` | **Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC)** | Tank Destroyer / Wheeled Recon | Veículos com canhões de alto calibre de alta velocidade sobre rodas. |
| `super_heavy_tank_destroyer_chassis` | **Caça-Tanques Superpesado** | Super Heavy Tank Destroyer | Caça-tanques pesadíssimos com blindagem e canhões monumentais. |
| `zombie` | **Cepa Viral Zumbi Comum** | Zombie Virus | Infectados comuns. |
| `zombie_brute` | **Cepa Zumbi Brutamontes (Brute)** | Zombie Brute | Infectados gigantescos mutantes. |
| `zombie_runner` | **Cepa Zumbi Veloz (Runner)** | Zombie Runner | Infectados de corrida veloz. |
| `medium_tank_aa_chassis` | **Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard)** | Self-Propelled AA (SPAAG) | Sistemas blindados combinados de canhões rápidos e mísseis antiaéreos de curto alcance. |
| `land_drone_equipment_type` | **Drones Terrestres e de Reconhecimento (UGV / Recon Drones)** | Land Drone Equipment | Sistemas não-tripulados de reconhecimento ótico e combate terrestre. |
| `CHIMERA_equipment` | **Equipamento Especial CHIMERA** | CHIMERA Special Equipment | Equipamento de guerra biológica/experimental. |
| `cnc_equipment_type` | **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | Command & Control (C&C) | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| `heavy_tank_chassis` | **Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator)** | Attack Helicopters | Helicópteros dedicados a apoio de fogo aéreo aproximado e destruição de blindados. |
| `heavy_tank_amphibious_chassis` | **Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip)** | Transport Helicopters | Helicópteros de asas rotativas para inserção rápida de tropas aeromóveis. |
| `medium_tank_rocket_chassis` | **Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS)** | Self-Propelled MLRS | Sistemas móveis de lançamento maciço de foguetes de saturação de área. |
| `L_AT_Equipment` | **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | Light ATGM | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| `H_AT_Equipment` | **Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)** | Mounted Heavy ATGM | Sistemas antitanque pesados montados em tripés ou veículos de apoio. |
| `nuclear_missile_equipment` | **Mísseis Balísticos Intercontinentais (ICBM Nucleares)** | Intercontinental Ballistic Missiles | Vetores de dissuasão nuclear intercontinental. |
| `nuclear_ballistic_missile_equipment` | **Mísseis Balísticos Nucleares de Médio Alcance** | Nuclear IRBM | Mísseis balísticos armados com ogivas termonucleares. |
| `ballistic_missile_equipment` | **Mísseis Balísticos de Médio Alcance (IRBM / Iskander / DF-21)** | Intermediate Range Ballistic Missiles | Mísseis balísticos táticos e estratégicos com ogivas convencionais ou de saturação. |
| `hypersonic_missile_equipment` | **Mísseis Hipersônicos de Cruzeiro** | Hypersonic Cruise Missiles | Mísseis de ultra-alta velocidade manobráveis no voo. |
| `sam_missile_equipment` | **Mísseis Superfície-Ar de Médio/Longo Alcance (SAM / Patriot / S-300)** | Surface to Air Missiles (SAM) | Baterias estratégicas e táticas de defesa aérea de longo alcance contra aeronaves e mísseis. |
| `guided_missile_equipment` | **Mísseis de Cruzeiro Terrestres (GLCM / Tomahawk / Kalibr)** | Ground Launched Cruise Missiles | Mísseis táticos de ataque ao solo de longo alcance lançados de terra. |
| `space_artillery_equipment_type` | **Relés de Controle de Fogo Orbital (Orbital Relay)** | Orbital Fire Control Relay | Terminais de satélite espacial para direcionamento de fogo de precisão extrema. |
| `AA_Equipment` | **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | MANPADS | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| `super_heavy_tank_chassis` | **Tanques Superpesados / Exoesqueletos Walker** | Super Heavy Tank / Walker Chassis | Veículos blindados superpesados experimentais de assalto urbano ou de choque. |
| `util_vehicle_type` | **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | Utility Vehicles | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| `heavy_util_vehicle_type` | **Veículos Utilitários Pesados (Caminhões de Transporte / Suprimento)** | Heavy Utility Vehicles | Caminhões táticos pesados para transporte de tropas motorizadas e apoio de artilharia. |
| `medium_tank_flame_chassis` | **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | Infantry Fighting Vehicle (IFV) | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |

---

## 2. Catálogo de Batalhões de Linha de Frente (`MD_land_units.txt`)

Os batalhões de linha de frente formam o núcleo de choque, manobra e defesa das divisões. A tabela a seguir detalha todos os atributos de base e os equipamentos requeridos por batalhão.

### 2.1 Infantaria Leve, Milícia & Segurança

| Batalhão (Código) | Nome PT / EN | Largura (CW) | Manpower | HP | Org | Defesa / Ruptura | Ataque Leve/Pesado | Blindagem / Perf. | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Militia**<br>*(ID: `Militia_Bat`)* | Militia  | 3 | 150 | 23 | 46 | Def: -0.2<br>Brk: -0.2 | Leve: -<br>Pes: - | Blind: -<br>Perf: -0.2 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **15x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **5x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) |
| **Milícia Motorizada**<br>*(ID: `Mot_Militia_Bat`)* | Motorized Militia | 4 | 150 | 20 | 45 | Def: -0.2<br>Brk: -0.2 | Leve: -<br>Pes: - | Blind: -<br>Perf: -0.2 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **15x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **5x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **15x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Mechanized Militia**<br>*(ID: `Mech_Militia_Bat`)* | Mechanized Militia | 4 | 120 | 18 | 43 | Def: -0.2<br>Brk: -0.2 | Leve: -<br>Pes: - | Blind: -<br>Perf: -0.2 | • **120x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **12x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **4x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **12x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **Infantaria Leve**<br>*(ID: `L_Inf_Bat`)* | Light Infantry | 3 | 200 | 20 | 46 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **200x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **20x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Infantaria Motorizada**<br>*(ID: `Mot_Inf_Bat`)* | Motorized Infantry | 4 | 200 | 17 | 40 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **200x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **20x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Heavy Motorized Infantry**<br>*(ID: `Hvy_Mot_Inf_Bat`)* | Heavy Motorized Infantry | 4 | 200 | 16 | 35 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **200x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **20x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos Utilitários Pesados (Caminhões de Transporte / Suprimento)<br>• **10x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW) |


### 2.2 Infantaria Mecanizada & Blindada

| Batalhão (Código) | Nome PT / EN | Largura (CW) | Manpower | HP | Org | Defesa / Ruptura | Ataque Leve/Pesado | Blindagem / Perf. | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Infantaria Mecanizada**<br>*(ID: `Mech_Inf_Bat`)* | Mechanized Infantry | 4 | 160 | 15 | 39 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **160x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **16x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **16x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **16x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **Infantaria Blindada**<br>*(ID: `Arm_Inf_Bat`)* | Armored Infantry | 4 | 120 | 13 | 33 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **120x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **12x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **6x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **12x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) |


### 2.3 Forças Especiais & Tropas de Terreno Especial

| Batalhão (Código) | Nome PT / EN | Largura (CW) | Manpower | HP | Org | Defesa / Ruptura | Ataque Leve/Pesado | Blindagem / Perf. | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Forças de Operações Especiais**<br>*(ID: `Special_Forces`)* | Special Operation Forces | 5 | 200 | 20 | 35 | Def: 1<br>Brk: 2 | Leve: 1.5<br>Pes: 1.5 | Blind: -<br>Perf: 1 | • **400x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |


### 2.4 Fuzileiros Navais (Amphibious Warfare)

| Batalhão (Código) | Nome PT / EN | Largura (CW) | Manpower | HP | Org | Defesa / Ruptura | Ataque Leve/Pesado | Blindagem / Perf. | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Infantaria da Marinha**<br>*(ID: `L_Marine_Bat`)* | Marine Infantry | 3 | 200 | 20 | 46 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **200x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Infantaria Motorizada de Fuzileiros**<br>*(ID: `Mot_Marine_Bat`)* | Motorized Marine Infantry | 4 | 200 | 17 | 40 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **200x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **10x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Infantaria Mecanizada de Fuzileiros**<br>*(ID: `Mech_Marine_Bat`)* | Mechanized Marine Infantry | 4 | 160 | 15 | 39 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **160x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **16x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **8x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **Infantaria Blindada de Fuzileiros**<br>*(ID: `Arm_Marine_Bat`)* | Armored Marine Infantry | 4 | 120 | 13 | 33 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **120x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **12x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **6x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) |
| **Marine Commandos**<br>*(ID: `L_Marine_Cdo_Bat`)* | Marine Commandos | 4 | 200 | 20 | 35 | Def: 1<br>Brk: 2 | Leve: 1.5<br>Pes: 1.5 | Blind: -<br>Perf: 1 | • **400x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |


### 2.5 Tropas Aerotransportadas & Aeromóveis

| Batalhão (Código) | Nome PT / EN | Largura (CW) | Manpower | HP | Org | Defesa / Ruptura | Ataque Leve/Pesado | Blindagem / Perf. | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Infantaria de Assalto Aéreo**<br>*(ID: `L_Air_assault_Bat`)* | Air Assault Infantry | 3 | 160 | 9 | 40 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **240x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **16x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **8x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **16x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **16x** Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip) |
| **Infantaria Aerotransportada Mecanizada**<br>*(ID: `Mech_Air_Inf_Bat`)* | Mechanized Airborne Infantry | 4 | 160 | 15 | 39 | Def: 0<br>Brk: 0.05 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **160x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **8x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **8x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **16x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **Infantaria Aerotransportada Blindada**<br>*(ID: `Arm_Air_Inf_Bat`)* | Armored Airborne Infantry | 4 | 120 | 13 | 33 | Def: 0<br>Brk: 0.05 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **120x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **6x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **6x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **12x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) |
| **Attack Helicopter Squadron**<br>*(ID: `attack_helo_bat`)* | Attack Helicopter Squadron | 2 | 60 | 4 | 15 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **12x** Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator)<br>• **12x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |


### 2.6 Blindados & Tanques de Guerra

| Batalhão (Código) | Nome PT / EN | Largura (CW) | Manpower | HP | Org | Defesa / Ruptura | Ataque Leve/Pesado | Blindagem / Perf. | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Light Tank Company**<br>*(ID: `L_arm_Bat`)* | Light Tank Company | 4 | 120 | 8 | 17 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **24x** Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC)<br>• **24x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Tank Company**<br>*(ID: `armor_Bat`)* | Tank Company | 4 | 120 | 8 | 17 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **24x** Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)<br>• **24x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |


### 2.7 Artilharia de Campanha & Foguetes

| Batalhão (Código) | Nome PT / EN | Largura (CW) | Manpower | HP | Org | Defesa / Ruptura | Ataque Leve/Pesado | Blindagem / Perf. | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Artillery Battery**<br>*(ID: `Arty_Bat`)* | Artillery Battery | 3 | 120 | 0.8 | 4 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **18x** Artilharia Rebocada (Towed Howitzers / M777 / D-30)<br>• **18x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **24x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **SP Artillery Battery**<br>*(ID: `SP_Arty_Bat`)* | SP Artillery Battery | 4 | 120 | 0.25 | 3 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **18x** Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S)<br>• **18x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **6x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **SP Rocket Battery**<br>*(ID: `SP_R_arty_Bat`)* | SP Rocket Battery | 4 | 120 | 0.25 | 3 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **18x** Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS)<br>• **18x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **6x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |


### 2.8 Defesa Antiaérea

| Batalhão (Código) | Nome PT / EN | Largura (CW) | Manpower | HP | Org | Defesa / Ruptura | Ataque Leve/Pesado | Blindagem / Perf. | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **SP Anti-Air Battery**<br>*(ID: `SP_AA_Bat`)* | SP Anti-Air Battery | 2 | 120 | 0.25 | 3 | Def: 0<br>Brk: 0 | Leve: -<br>Pes: - | Blind: -<br>Perf: - | • **18x** Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard)<br>• **18x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **6x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |


---

## 3. Catálogo de Companhias de Suporte Divisional (`MD_division_support.txt`)

As companhias de suporte divisional fornecem bônus vitais de sustentação logística, velocidade de recuperação, inteligência, comunicações e mobilidade.

| Companhia de Suporte | ID Técnico | Manpower | Largura | Org | HP | Peso | Suprimento | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Unmanned Recce Platoon** | `Drone_Recce_Comp` | 50 | 1 | 15 | 3 | 0.33 | 0.04 | • **50x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **5x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **25x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **25x** Drones Terrestres e de Reconhecimento (UGV / Recon Drones) |
| **Heavy Engineer Company** | `H_Engi_Comp` | 200 | 2 | 25 | 6 | 0.5 | 0 | • **200x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **4x** Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) |
| **Engineer Company** | `L_Engi_Comp` | 120 | 1 | 30 | 8 | 0.5 | 0 | • **120x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **12x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **12x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Ranger Recce Platoon** | `L_Ranger_Recce_Comp` | 80 | 1 | 18 | 8 | 0.2 | 0 | • **80x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **8x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **4x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **8x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Sniper Platoon** | `Sniper_company` | 50 | 1 | 15 | 2 | 0.2 | 0 | • **50x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **25x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Airmobile Maintenance Company** | `airmobile_maintenance_company` | 200 | 1 | 20 | 0.6 | 0.1 | 0 | • **20x** Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip)<br>• **40x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **200x** Armas Leves (Small Arms / Fuzis de Assalto) |
| **Maintenance Company** | `combat_maintenance_company` | 200 | 1 | 23 | 1 | 0.1 | 0 | • **40x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **200x** Armas Leves (Small Arms / Fuzis de Assalto) |
| **Batalhão de Apoio ao Serviço de Combate** | `combat_service_support_company` | 300 | 1 | 23 | 1 | 0.1 | 0 | • **60x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **30x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **300x** Armas Leves (Small Arms / Fuzis de Assalto) |
| **Communications Company** | `communications_company` | 100 | 2 | 25 | 0.2 | 0.1 | 0 | • **100x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **100x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Helicopter Combat Service Support Squadron** | `helicopter_combat_service_support` | 200 | 1 | 20 | 0.6 | 0.1 | 0 | • **20x** Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip)<br>• **40x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Military Police Detachment** | `military_police_attachment` | 200 | 1 | 15 | 1 | 0.1 | 0.02 | • **100x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **200x** Armas Leves (Small Arms / Fuzis de Assalto) |
| **Pathfinder Platoon** | `pathfinder_company` | 50 | 0 | 15 | 0.2 | 0.1 | 0 | • **50x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **100x** Armas Leves (Small Arms / Fuzis de Assalto) |

---

## 4. Catálogo de Suporte Regimental (`MD_regimental_support.txt`)

O suporte regimental é uma inovação tática do Millennium Dawn. Diferente do suporte divisional (limitado a 5 slots no designer básico), os suportes regimentais agregam armas pesadas, reconhecimento de combate, fogo de saturação e defesa antiaérea diretamente aos regimentos sem ocupar largura de combate excessiva (largura 0).

| Unidade de Suporte Regimental | ID Técnico | Manpower | Largura | Org | HP | Supressão | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| **Anti-Air Battery** | `AA_company` | 90 | 0 | 30 | 5 | 0.0 | • **90x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **18x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **90x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Infantry Anti-Tank Platoon** | `AT_company` | 90 | 0 | 30 | 5 | 0.0 | • **90x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **18x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **9x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Heavy Mechanized Recce Platoon** | `Arm_Recce_Comp` | 40 | 0 | 18 | 4 | 1 | • **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **4x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **4x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **4x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **4x** Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)<br>• **4x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Artillery Platoon** | `Arty_Battery` | 40 | 0 | 20 | 3 | 1 | • **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **6x** Artilharia Rebocada (Towed Howitzers / M777 / D-30)<br>• **6x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Combat Engineer Company** | `Combat_engineer_company` | 100 | 0 | 30 | 5 | 0.0 | • **100x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **10x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Mortar Battery** | `Heavy_mortar_company` | 90 | 0 | 25 | 5 | 0.0 | • **120x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **9x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **15x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Infantry Recce Platoon** | `L_Recce_Comp` | 100 | 0 | 30 | 5 | 1 | • **100x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **5x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **10x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Understrength Armored Infantry Battalion** | `Light_Arm_Inf_Bat` | 320 | 0 | 10 | 15 | 0 | • **30x** Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) |
| **Understrength Air Assault Infantry Battalion** | `Light_L_Air_assault_Bat` | 250 | 0 | 15 | 10 | 0 | • **30x** Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip) |
| **Understrength Light Tank Battalion** | `Light_L_arm_Bat` | 95 | 0 | 15 | 0.25 | 0 | • **21x** Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) |
| **Understrength Mechanized Infantry Battalion** | `Light_Mech_Inf_Bat` | 300 | 0 | 20 | 15 | 0 | • **30x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **Understrength Self-Propelled Air Defence Battalion** | `Light_SP_AA_Bat` | 60 | 0 | 1 | 0.5 | 0 | • **9x** Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) |
| **Understrength Self-Propelled Artillery Battalion** | `Light_SP_Arty_Bat` | 95 | 0 | 1 | 0.25 | 0 | • **9x** Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) |
| **Understrength Self-Propelled Rocket Artillery Battalion** | `Light_SP_R_arty_Bat` | 95 | 0 | 1 | 0.5 | 0 | • **9x** Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS) |
| **Understrength Tank Battalion** | `Light_armor_Bat` | 95 | 0 | 10 | 0.25 | 0 | • **21x** Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) |
| **Understrength Attack Helicopter Regiment** | `Light_attack_helo_bat` | 95 | 0 | 5 | 0.25 | 0 | • **9x** Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator) |
| **Mechanized Recce Platoon** | `Mech_Recce_Comp` | 60 | 0 | 20 | 4 | 1 | • **60x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **6x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **6x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **6x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **6x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)<br>• **6x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Militia Recce Platoon** | `Militia_Recce_Comp` | 40 | 0 | 30 | 5 | 1 | • **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **4x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **4x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Mounted Anti-Tank Battery** | `Mot_AT_company` | 180 | 0 | 20 | 1 | 0.0 | • **180x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **18x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **18x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **6x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Motorized Recce Platoon** | `Mot_Recce_Comp` | 80 | 0 | 25 | 4 | 1 | • **80x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **8x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **8x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **8x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **8x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **SP Anti-Air Platoon** | `SP_AA_Battery` | 40 | 0 | 15 | 3 | 0.5 | • **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **6x** Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard)<br>• **6x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **6x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **SP Rocket Platoon** | `SP_R_arty_battery` | 40 | 0 | 15 | 3 | 1 | • **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **6x** Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS)<br>• **6x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **6x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **SP Artillery Platoon** | `SP_arty_battery` | 40 | 0 | 15 | 3 | 1 | • **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **6x** Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S)<br>• **6x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **6x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Weapons Company** | `Weapons_company` | 100 | 0 | 30 | 5 | 0.5 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Airmobile Artillery Platoon** | `air_assault_arty_battery` | 40 | 0 | 15 | 3 | 1 | • **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **6x** Artilharia Rebocada (Towed Howitzers / M777 / D-30)<br>• **6x** Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip)<br>• **6x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Naval Landing Detachment** | `amphibious_landing_detachment` | 100 | 1 | 20 | 0.2 | 0 | • **10x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **100x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **5x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW) |
| **Tank Platoon** | `armor_Comp` | 40 | 0 | 15 | 3 | 0 | • **8x** Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)<br>• **8x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Armored Recce Platoon** | `armor_Recce_Comp` | 40 | 0 | 15 | 3 | 1 | • **8x** Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC)<br>• **8x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Attack Helicopter Flight** | `attack_helo_comp` | 20 | 0 | 15 | 3 | 1 | • **4x** Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator)<br>• **4x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **FPV Drone Platoon** | `drone_tactical_company` | 40 | 0 | 25 | 4 | 0.5 | • **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **16x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **8x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **120x** Drones Terrestres e de Reconhecimento (UGV / Recon Drones) |

---

## 5. Catálogo de Quartel-General & Comando (`MD_hq_support_companies.txt`)

Companhias de comando, estado-maior e ligação aérea/naval especializadas.

| Companhia HQ / Comando | ID Técnico | Manpower | Org | HP | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :--- |
| **HQ Armored Security Detachment** | `hq_Arm_Inf_Bat` | 135 | 30 | 35 | • **135x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **9x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **9x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **5x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **24x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **15x** Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) |
| **HQ Air Assault Security Detachment** | `hq_Mech_Air_Inf_Bat` | 150 | 35 | 40 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **5x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **30x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **15x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **HQ Mechanized Infantry Security Detachment** | `hq_Mech_Inf_Bat` | 150 | 35 | 40 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **5x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **30x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **15x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **HQ Marine Security Detachment** | `hq_Mech_Marine_Bat` | 150 | 35 | 40 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **10x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **5x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **30x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **15x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **HQ Motorized Infantry Security Detachment** | `hq_Mot_Inf_Bat` | 150 | 40 | 45 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **12x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **6x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **32x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **15x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **HQ Air Liaison Company** | `hq_air_liaison` | 200 | 30 | 1 | • **15x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **35x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **HQ Heavy Cavalry Company** | `hq_armor` | 200 | 30 | 1 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **8x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **4x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **3x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **70x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **40x** Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) |
| **HQ Engineer Company** | `hq_engineer` | 200 | 30 | 1 | • **30x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **HQ Infantry Security Detachment** | `hq_infantry` | 150 | 40 | 50 | • **150x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **5x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **30x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **HQ Logistics Company** | `hq_logistics` | 200 | 30 | 1 | • **50x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **30x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **15x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **HQ Maintenance Company** | `hq_maintenance` | 200 | 30 | 1 | • **50x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **20x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **30x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **HQ Mechanized Infantry Company** | `hq_mech` | 200 | 30 | 1 | • **180x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **8x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **4x** Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)<br>• **3x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **70x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **40x** Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) |
| **HQ Motorized Infantry Company** | `hq_mot` | 200 | 30 | 1 | • **180x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **8x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **3x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **50x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **40x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **HQ Naval Liaison Company** | `hq_naval_liaison` | 200 | 30 | 1 | • **20x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **40x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **30x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **HQ Reconnaissance Company** | `hq_recon` | 200 | 30 | 1 | • **100x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **6x** Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)<br>• **3x** Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)<br>• **30x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **HQ Special Operations Company** | `hq_specops` | 200 | 30 | 1 | • **20x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees)<br>• **100x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **40x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **HQ Support Company** | `hq_support_company` | 200 | 30 | 1 | • **50x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **100x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **10x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |

---

## 6. Unidades de Mísseis Terrestres e Especiais

Baterias de mísseis guiados, mísseis balísticos de teatro, sistemas antiaéreos estratégicos SAM e unidades especiais.

| Unidade Especial / Míssil | ID Técnico | Manpower | Org | HP | Equipamentos Requeridos (`need`) |
| :--- | :--- | :---: | :---: | :---: | :--- |
| **Bellatoris** | `ALN_bellatoris` | 150 | 115 | 125 | • **5x** Equipamento Especial CHIMERA |
| **Brachionis** | `ALN_brachionis` | 150 | 115 | 100 | • **5x** Equipamento Especial CHIMERA |
| **Gravis** | `ALN_gravis` | 150 | 100 | 95 | • **5x** Equipamento Especial CHIMERA |
| **1st. gen. High Agility Combat System** | `HACS_Mech` | 100 | 66 | 105 | • **8x** Armadura Exoesqueleto HACS Mk I |
| **2nd. gen. High Agility Combat System** | `HACS_Mech_2` | 100 | 88 | 116 | • **8x** Armadura Exoesqueleto HACS Mk II |
| **3rd. gen. High Agility Combat System** | `HACS_Mech_3` | 100 | 132 | 132 | • **8x** Armadura Exoesqueleto HACS Mk III |
| **Marechaussee Support Battalion** | `HOL_marechaussee_support_company` | 250 | 23 | 3 | • **250x** Armas Leves (Small Arms / Fuzis de Assalto)<br>• **50x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)<br>• **20x** Veículos Utilitários Leves (4x4 / Jeeps / Humvees) |
| **Mísseis Balísticos** | `ballistic_missile` | 0 | 0 | 0 | • **1x** Mísseis Balísticos de Médio Alcance (IRBM / Iskander / DF-21) |
| **Cruise Missile** | `guided_missile` | 0 | 0 | 0 | • **1x** Mísseis de Cruzeiro Terrestres (GLCM / Tomahawk / Kalibr) |
| **Heavy Walker Company** | `heavy_walker_tank_battalion` | 240 | 15 | 20 | • **42x** Artilharia Superpesada Autopropulsada<br>• **24x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **hypersonic missile** | `hypersonic_missile` | 0 | 0 | 0 | • **1x** Mísseis Hipersônicos de Cruzeiro |
| **Heavy Walker Company (Light)** | `light_heavy_walker_tank_battalion` | 240 | 15 | 20 | • **12x** Artilharia Superpesada Autopropulsada |
| **Light Walker Company (Light)** | `light_light_walker_tank_battalion` | 240 | 15 | 20 | • **12x** Caça-Tanques Superpesado |
| **Medium Walker Company (Light)** | `light_medium_walker_battalion` | 240 | 15 | 20 | • **12x** Tanques Superpesados / Exoesqueletos Walker |
| **Light Walker Company** | `light_walker_tank_battalion` | 240 | 15 | 20 | • **42x** Caça-Tanques Superpesado<br>• **24x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **Medium Walker Company** | `medium_walker_battalion` | 240 | 15 | 20 | • **42x** Tanques Superpesados / Exoesqueletos Walker<br>• **24x** Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) |
| **NIRBM** | `nuclear_ballistic_missile` | 0 | 0 | 0 | • **1x** Mísseis Balísticos Nucleares de Médio Alcance |
| **ICBM** | `nuclear_missile` | 0 | 0 | 0 | • **1x** Mísseis Balísticos Intercontinentais (ICBM Nucleares) |
| **Mísseis Superfície-Ar** | `sam_missile` | 0 | 0 | 0 | • **1x** Mísseis Superfície-Ar de Médio/Longo Alcance (SAM / Patriot / S-300) |
| **Space Artillery Support Battery** | `space_artillery_support_company` | 25 | 1.6 | 0.25 | • **20x** Relés de Controle de Fogo Orbital (Orbital Relay) |
| **Brute Strain** | `zombie_brute` | 5.000 | 4 | 25 | • **1x** Cepa Zumbi Brutamontes (Brute) |
| **Runner Strain** | `zombie_runner` | 1.500 | 2 | 8 | • **1x** Cepa Zumbi Veloz (Runner) |
| **Zombie Horde** | `zombies` | 3.000 | 3 | 15 | • **1x** Cepa Viral Zumbi Comum |

---

## 7. Templates Padrão de Divisão da IA do Millennium Dawn

Esta seção contém **todos os 37 templates terrestres pré-configurados** do Millennium Dawn (`MD_generic.txt` e `MD_god_of_war.txt`).

Para cada template, são apresentados os **regimentos de combate**, as **companhias de suporte**, as **estatísticas consolidadas calculadas** e a **lista exata total de equipamentos requeridos** para colocar a divisão completa em campo.

### 7.1 Template: `Militia_garrison` — Militia garrison

- **Categoria / Papel Doutrinário:** `garrison_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **4x** Militia (`Militia_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **600 homens** | **12** | **92.0** | **46.0** | **0.0** | **2.0** | **2.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **600 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **60 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **20 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.2 Template: `L_Inf_gar` — L Inf gar

- **Categoria / Papel Doutrinário:** `garrison_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **6x** Infantaria Leve (`L_Inf_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.200 homens** | **18** | **120.0** | **46.0** | **0.0** | **6.0** | **3.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.200 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **120 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **120 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **120 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |

---

### 7.3 Template: `Militia_generic` — Militia generic

- **Categoria / Papel Doutrinário:** `Militia_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **12x** Militia (`Militia_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.800 homens** | **36** | **276.0** | **46.0** | **0.0** | **6.0** | **6.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.800 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **180 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **60 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.4 Template: `militia_artillery_brigade` — militia artillery brigade

- **Categoria / Papel Doutrinário:** `Militia_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **12x** Militia (`Militia_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.800 homens** | **36** | **276.0** | **46.0** | **0.0** | **6.0** | **6.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.800 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **180 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **60 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.5 Template: `Mot_Militia_generic` — Mot Militia generic

- **Categoria / Papel Doutrinário:** `Militia_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Milícia Motorizada (`Mot_Militia_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** Engineer Company (`L_Engi_Comp`)
- **1x** Sniper Platoon (`Sniper_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.870 homens** | **36** | **172.0** | **37.6** | **0.0** | **13.0** | **4.9** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.870 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **182 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **137 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **120 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **40 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.6 Template: `L_Inf_emergency_brigade` — L Inf emergency brigade

- **Categoria / Papel Doutrinário:** `L_Inf_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **6x** Infantaria Leve (`L_Inf_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.200 homens** | **18** | **120.0** | **46.0** | **0.0** | **6.0** | **3.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.200 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **120 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **120 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **120 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |

---

### 7.7 Template: `L_Inf_brigade` — L Inf brigade

- **Categoria / Papel Doutrinário:** `L_Inf_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **12x** Infantaria Leve (`L_Inf_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.400 homens** | **36** | **240.0** | **46.0** | **0.0** | **12.0** | **6.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **2.400 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **240 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **240 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **240 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |

---

### 7.8 Template: `L_Inf_artillery_brigade` — L Inf artillery brigade

- **Categoria / Papel Doutrinário:** `L_Inf_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **20x** Infantaria Leve (`L_Inf_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** Engineer Company (`L_Engi_Comp`)
- **1x** Sniper Platoon (`Sniper_company`)
- **1x** Communications Company (`communications_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **4.770 homens** | **66** | **412.2** | **41.4** | **0.0** | **21.0** | **11.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **4.770 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **637 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **400 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **400 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **72 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.9 Template: `light_marine_brigades` — light marine brigades

- **Categoria / Papel Doutrinário:** `marines_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **12x** Infantaria da Marinha (`L_Marine_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.400 homens** | **36** | **240.0** | **46.0** | **0.0** | **12.0** | **6.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **2.400 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **240 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **240 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **120 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.10 Template: `marine_commando_division` — marine commando division

- **Categoria / Papel Doutrinário:** `marines_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **12x** Marine Commandos (`L_Marine_Cdo_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** Engineer Company (`L_Engi_Comp`)
- **1x** Sniper Platoon (`Sniper_company`)
- **1x** Communications Company (`communications_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3.170 homens** | **54** | **252.2** | **31.5** | **0.0** | **13.0** | **7.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **5.570 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **477 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **240 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **120 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **72 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.11 Template: `mot_marines_brigades` — mot marines brigades

- **Categoria / Papel Doutrinário:** `marines_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Infantaria Motorizada de Fuzileiros (`Mot_Marine_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** Engineer Company (`L_Engi_Comp`)
- **1x** Sniper Platoon (`Sniper_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.270 homens** | **36** | **148.0** | **34.2** | **0.0** | **13.0** | **4.9** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **2.270 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **297 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **222 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **160 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)** | `H_AT_Equipment` | **80 un.** | Sistemas antitanque pesados montados em tripés ou veículos de apoio. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **80 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.12 Template: `mot_marines_division` — mot marines division

- **Categoria / Papel Doutrinário:** `marines_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **16x** Infantaria Motorizada de Fuzileiros (`Mot_Marine_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3.700 homens** | **66** | **274.0** | **38.1** | **0.0** | **25.0** | **8.2** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **3.700 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **420 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **370 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **320 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)** | `H_AT_Equipment` | **160 un.** | Sistemas antitanque pesados montados em tripés ou veículos de apoio. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **160 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.13 Template: `mech_marines_brigade` — mech marines brigade

- **Categoria / Papel Doutrinário:** `marines_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Infantaria Mecanizada de Fuzileiros (`Mech_Marine_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.780 homens** | **34** | **122.0** | **35.8** | **0.0** | **9.0** | **8.2** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.780 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **260 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)** | `medium_tank_amphibious_chassis` | **160 un.** | Blindados com rodas ou lagartas para transporte protegido de esquadras de infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **128 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)** | `H_AT_Equipment` | **80 un.** | Sistemas antitanque pesados montados em tripés ou veículos de apoio. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **64 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **50 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.14 Template: `armored_marines_brigade` — armored marines brigade

- **Categoria / Papel Doutrinário:** `marines_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Infantaria Blindada de Fuzileiros (`Arm_Marine_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.460 homens** | **34** | **106.0** | **31.0** | **0.0** | **9.0** | **8.2** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.460 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **260 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **160 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **96 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)** | `H_AT_Equipment` | **80 un.** | Sistemas antitanque pesados montados em tripés ou veículos de apoio. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **50 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **48 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.15 Template: `Special_Forces_generic` — Special Forces generic

- **Categoria / Papel Doutrinário:** `Special_Forces_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **7x** Forças de Operações Especiais (`Special_Forces`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.700 homens** | **36** | **141.0** | **33.5** | **0.0** | **7.5** | **3.6** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **3.100 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **200 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **140 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **70 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **30 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.16 Template: `special_forces_division` — special forces division

- **Categoria / Papel Doutrinário:** `Special_Forces_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **13x** Forças de Operações Especiais (`Special_Forces`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** Engineer Company (`L_Engi_Comp`)
- **1x** Sniper Platoon (`Sniper_company`)
- **1x** Communications Company (`communications_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3.370 homens** | **71** | **272.2** | **31.7** | **0.0** | **14.0** | **7.5** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **5.970 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **497 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **260 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **130 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **72 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.17 Template: `air_assault_brigade` — air assault brigade

- **Categoria / Papel Doutrinário:** `Air_heli_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **12x** Infantaria de Assalto Aéreo (`L_Air_assault_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.920 homens** | **36** | **108.0** | **40.0** | **0.0** | **24.0** | **6.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **2.880 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **192 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **192 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip)** | `heavy_tank_amphibious_chassis` | **192 un.** | Helicópteros de asas rotativas para inserção rápida de tropas aeromóveis. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **96 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.18 Template: `air_assault_division` — air assault division

- **Categoria / Papel Doutrinário:** `Air_heli_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **20x** Infantaria de Assalto Aéreo (`L_Air_assault_Bat`)
- **3x** Attack Helicopter Squadron (`attack_helo_bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3.380 homens** | **66** | **192.0** | **36.7** | **0.0** | **43.0** | **13.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **4.800 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **356 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **320 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip)** | `heavy_tank_amphibious_chassis` | **320 un.** | Helicópteros de asas rotativas para inserção rápida de tropas aeromóveis. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **160 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator)** | `heavy_tank_chassis` | **36 un.** | Helicópteros dedicados a apoio de fogo aéreo aproximado e destruição de blindados. |

---

### 7.19 Template: `attack_helicopter_brigade` — attack helicopter brigade

- **Categoria / Papel Doutrinário:** `Air_heli_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **10x** Attack Helicopter Squadron (`attack_helo_bat`)
- **5x** Infantaria de Assalto Aéreo (`L_Air_assault_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.400 homens** | **35** | **85.0** | **23.3** | **0.0** | **20.0** | **12.5** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.200 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **200 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator)** | `heavy_tank_chassis` | **120 un.** | Helicópteros dedicados a apoio de fogo aéreo aproximado e destruição de blindados. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **80 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip)** | `heavy_tank_amphibious_chassis` | **80 un.** | Helicópteros de asas rotativas para inserção rápida de tropas aeromóveis. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **40 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.20 Template: `Air_Mech_generic` — Air Mech generic

- **Categoria / Papel Doutrinário:** `Air_mech_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **9x** Infantaria Aerotransportada Mecanizada (`Mech_Air_Inf_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.440 homens** | **36** | **135.0** | **39.0** | **0.0** | **18.0** | **9.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.440 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)** | `medium_tank_amphibious_chassis` | **180 un.** | Blindados com rodas ou lagartas para transporte protegido de esquadras de infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **144 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **72 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **72 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.21 Template: `Air_Arm_generic` — Air Arm generic

- **Categoria / Papel Doutrinário:** `Air_mech_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **9x** Infantaria Aerotransportada Blindada (`Arm_Air_Inf_Bat`)

**Companhias de Suporte:**
- *Nenhum*

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.080 homens** | **36** | **117.0** | **33.0** | **0.0** | **22.5** | **9.0** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.080 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **180 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **108 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **54 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **54 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.22 Template: `infantry_generic` — infantry generic

- **Categoria / Papel Doutrinário:** `infantry_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Infantaria Motorizada (`Mot_Inf_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** Engineer Company (`L_Engi_Comp`)
- **1x** Sniper Platoon (`Sniper_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.270 homens** | **36** | **148.0** | **34.2** | **0.0** | **17.0** | **8.9** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **2.270 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **297 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **222 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **160 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **160 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.23 Template: `infantry_artillery_brigade` — infantry artillery brigade

- **Categoria / Papel Doutrinário:** `infantry_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **10x** Infantaria Motorizada (`Mot_Inf_Bat`)
- **8x** Artillery Battery (`Arty_Bat`)

**Companhias de Suporte:**
- **1x** Communications Company (`communications_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3.060 homens** | **66** | **176.6** | **24.1** | **0.0** | **28.0** | **10.9** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **2.100 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **444 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **402 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **200 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **200 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Artilharia Rebocada (Towed Howitzers / M777 / D-30)** | `artillery_equipment` | **144 un.** | Obuseiros de campanha de 105mm/155mm rebocados por caminhões ou utilitários. |

---

### 7.24 Template: `mechanized_generic` — mechanized generic

- **Categoria / Papel Doutrinário:** `APC_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Infantaria Mecanizada (`Mech_Inf_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** Engineer Company (`L_Engi_Comp`)
- **1x** Sniper Platoon (`Sniper_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.950 homens** | **36** | **132.0** | **33.6** | **0.0** | **17.0** | **8.9** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.950 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **265 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)** | `medium_tank_amphibious_chassis` | **160 un.** | Blindados com rodas ou lagartas para transporte protegido de esquadras de infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **128 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **128 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **62 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.25 Template: `mechanized_divisions` — mechanized divisions

- **Categoria / Papel Doutrinário:** `APC_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **12x** Infantaria Mecanizada (`Mech_Inf_Bat`)
- **12x** Tank Company (`armor_Bat`)

**Companhias de Suporte:**
- **1x** Heavy Engineer Company (`H_Engi_Comp`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3.560 homens** | **98** | **282.0** | **27.9** | **0.0** | **54.5** | **30.5** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **2.120 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **500 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | `medium_tank_chassis` | **292 un.** | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| **Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)** | `medium_tank_amphibious_chassis` | **240 un.** | Blindados com rodas ou lagartas para transporte protegido de esquadras de infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **192 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **192 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **20 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.26 Template: `ifv_infantry_generic` — ifv infantry generic

- **Categoria / Papel Doutrinário:** `IFV_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Infantaria Blindada (`Arm_Inf_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** Engineer Company (`L_Engi_Comp`)
- **1x** Sniper Platoon (`Sniper_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.630 homens** | **36** | **116.0** | **29.6** | **0.0** | **21.0** | **8.9** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.630 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **233 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **160 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **96 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **62 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **48 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.27 Template: `ifv_infantry_divisions` — ifv infantry divisions

- **Categoria / Papel Doutrinário:** `IFV_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **12x** Infantaria Blindada (`Arm_Inf_Bat`)
- **12x** Tank Company (`armor_Bat`)

**Companhias de Suporte:**
- **1x** Heavy Engineer Company (`H_Engi_Comp`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3.080 homens** | **98** | **258.0** | **25.0** | **0.0** | **60.5** | **30.5** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.640 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **452 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | `medium_tank_chassis` | **292 un.** | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **240 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **144 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **72 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **20 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.28 Template: `armor_generic` — armor generic

- **Categoria / Papel Doutrinário:** `armor_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **10x** Tank Company (`armor_Bat`)
- **6x** Infantaria Blindada (`Arm_Inf_Bat`)

**Companhias de Suporte:**
- **1x** Communications Company (`communications_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.020 homens** | **66** | **158.2** | **23.1** | **0.0** | **40.0** | **21.1** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **820 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **412 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | `medium_tank_chassis` | **240 un.** | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **120 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **72 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **36 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **10 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.29 Template: `light_armor_division` — light armor division

- **Categoria / Papel Doutrinário:** `armor_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **10x** Light Tank Company (`L_arm_Bat`)
- **6x** Infantaria Mecanizada (`Mech_Inf_Bat`)

**Companhias de Suporte:**
- **1x** Communications Company (`communications_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.260 homens** | **66** | **170.2** | **25.2** | **0.0** | **37.0** | **21.1** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.060 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **436 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC)** | `medium_tank_destroyer_chassis` | **240 un.** | Veículos com canhões de alto calibre de alta velocidade sobre rodas. |
| **Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)** | `medium_tank_amphibious_chassis` | **120 un.** | Blindados com rodas ou lagartas para transporte protegido de esquadras de infantaria. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **96 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **96 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **10 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |

---

### 7.30 Template: `armor_division` — armor division

- **Categoria / Papel Doutrinário:** `armor_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **10x** Tank Company (`armor_Bat`)
- **6x** Infantaria Blindada (`Arm_Inf_Bat`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Maintenance Company (`combat_maintenance_company`)
- **1x** SP Anti-Air Platoon (`SP_AA_Battery`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.460 homens** | **66** | **163.0** | **22.6** | **0.0** | **41.5** | **22.45** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.260 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **418 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | `medium_tank_chassis` | **240 un.** | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **120 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **72 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **56 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **36 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard)** | `medium_tank_aa_chassis` | **6 un.** | Sistemas blindados combinados de canhões rápidos e mísseis antiaéreos de curto alcance. |

---

### 7.31 Template: `hq_default` — hq default

- **Categoria / Papel Doutrinário:** `hq_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **2x** HQ Motorized Infantry Security Detachment (`hq_Mot_Inf_Bat`)

**Companhias de Suporte:**
- **1x** HQ Support Company (`hq_support_company`)
- **1x** HQ Engineer Company (`hq_engineer`)
- **1x** HQ Maintenance Company (`hq_maintenance`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **900 homens** | **9** | **93.0** | **34.0** | **0.0** | **4.0** | **2.3** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **600 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **164 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **80 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **24 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **12 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.32 Template: `hq_advanced` — hq advanced

- **Categoria / Papel Doutrinário:** `hq_generic` (Templates Padrão de Doutrina da IA (Generic Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_generic.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **3x** HQ Mechanized Infantry Security Detachment (`hq_Mech_Inf_Bat`)

**Companhias de Suporte:**
- **1x** HQ Support Company (`hq_support_company`)
- **1x** HQ Engineer Company (`hq_engineer`)
- **1x** HQ Maintenance Company (`hq_maintenance`)
- **1x** HQ Heavy Cavalry Company (`hq_armor`)
- **1x** HQ Air Liaison Company (`hq_air_liaison`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.450 homens** | **14** | **125.0** | **31.9** | **0.0** | **4.5** | **3.5** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **940 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **295 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **65 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)** | `medium_tank_amphibious_chassis` | **45 un.** | Blindados com rodas ou lagartas para transporte protegido de esquadras de infantaria. |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **40 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **38 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)** | `H_AT_Equipment` | **34 un.** | Sistemas antitanque pesados montados em tripés ou veículos de apoio. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **18 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |

---

### 7.33 Template: `Arm_Air_assault_brigade` — Arm Air assault brigade

- **Categoria / Papel Doutrinário:** `Air_heli_god_of_war` (Templates Avançados - Regra God of War (Elite War Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_god_of_war.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Attack Helicopter Squadron (`attack_helo_bat`)
- **6x** Infantaria de Assalto Aéreo (`L_Air_assault_Bat`)

**Companhias de Suporte:**
- **1x** Helicopter Combat Service Support Squadron (`helicopter_combat_service_support`)
- **1x** Airmobile Artillery Platoon (`air_assault_arty_battery`)
- **1x** Attack Helicopter Flight (`attack_helo_comp`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.700 homens** | **35** | **92.6** | **24.1** | **0.0** | **22.5** | **11.7** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.480 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **242 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip)** | `heavy_tank_amphibious_chassis` | **122 un.** | Helicópteros de asas rotativas para inserção rápida de tropas aeromóveis. |
| **Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator)** | `heavy_tank_chassis` | **100 un.** | Helicópteros dedicados a apoio de fogo aéreo aproximado e destruição de blindados. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **96 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **48 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Artilharia Rebocada (Towed Howitzers / M777 / D-30)** | `artillery_equipment` | **6 un.** | Obuseiros de campanha de 105mm/155mm rebocados por caminhões ou utilitários. |

---

### 7.34 Template: `ifv_brigade` — ifv brigade

- **Categoria / Papel Doutrinário:** `Mech_inf_god_of_war` (Templates Avançados - Regra God of War (Elite War Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_god_of_war.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **10x** Infantaria Blindada (`Arm_Inf_Bat`)
- **6x** SP Artillery Battery (`SP_Arty_Bat`)

**Companhias de Suporte:**
- **1x** Mechanized Recce Platoon (`Mech_Recce_Comp`)
- **1x** Heavy Engineer Company (`H_Engi_Comp`)
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** SP Anti-Air Platoon (`SP_AA_Battery`)
- **1x** Tank Platoon (`armor_Comp`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.560 homens** | **67** | **148.5** | **21.2** | **0.0** | **33.5** | **20.85** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.800 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **328 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **200 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **126 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S)** | `medium_tank_artillery_chassis` | **108 un.** | Obuseiros de 155mm/152mm montados sobre chassis blindados autopropulsados. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **92 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **66 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | `medium_tank_chassis` | **12 un.** | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| **Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)** | `H_AT_Equipment` | **6 un.** | Sistemas antitanque pesados montados em tripés ou veículos de apoio. |
| **Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker)** | `medium_tank_amphibious_chassis` | **6 un.** | Blindados com rodas ou lagartas para transporte protegido de esquadras de infantaria. |
| **Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard)** | `medium_tank_aa_chassis` | **6 un.** | Sistemas blindados combinados de canhões rápidos e mísseis antiaéreos de curto alcance. |

---

### 7.35 Template: `tank_brigade` — tank brigade

- **Categoria / Papel Doutrinário:** `Tank_god_of_war` (Templates Avançados - Regra God of War (Elite War Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_god_of_war.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **10x** Tank Company (`armor_Bat`)
- **4x** Infantaria Blindada (`Arm_Inf_Bat`)

**Companhias de Suporte:**
- **1x** Heavy Engineer Company (`H_Engi_Comp`)
- **1x** SP Anti-Air Platoon (`SP_AA_Battery`)
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **2.220 homens** | **59** | **142.0** | **21.5** | **0.0** | **36.5** | **20.85** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.020 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **374 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | `medium_tank_chassis` | **244 un.** | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **80 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **56 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **48 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **24 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard)** | `medium_tank_aa_chassis` | **6 un.** | Sistemas blindados combinados de canhões rápidos e mísseis antiaéreos de curto alcance. |

---

### 7.36 Template: `marines_brigade` — marines brigade

- **Categoria / Papel Doutrinário:** `Marines_god_of_war` (Templates Avançados - Regra God of War (Elite War Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_god_of_war.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **8x** Infantaria Blindada de Fuzileiros (`Arm_Marine_Bat`)

**Companhias de Suporte:**
- **1x** Heavy Engineer Company (`H_Engi_Comp`)
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** SP Anti-Air Platoon (`SP_AA_Battery`)
- **1x** Attack Helicopter Flight (`attack_helo_comp`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1.520 homens** | **35** | **117.0** | **28.5** | **0.0** | **10.5** | **10.35** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **1.500 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **250 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder)** | `medium_tank_flame_chassis` | **160 un.** | Blindados pesados com canhões automáticos de 20-30mm e mísseis antitanque embutidos. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **96 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW)** | `H_AT_Equipment` | **80 un.** | Sistemas antitanque pesados montados em tripés ou veículos de apoio. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **56 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **48 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard)** | `medium_tank_aa_chassis` | **6 un.** | Sistemas blindados combinados de canhões rápidos e mísseis antiaéreos de curto alcance. |
| **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | `medium_tank_chassis` | **4 un.** | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| **Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator)** | `heavy_tank_chassis` | **4 un.** | Helicópteros dedicados a apoio de fogo aéreo aproximado e destruição de blindados. |

---

### 7.37 Template: `special_forces_brigade` — special forces brigade

- **Categoria / Papel Doutrinário:** `Special_forces_god_of_war` (Templates Avançados - Regra God of War (Elite War Doctrine))
- **Origem no Mod:** `common/ai_templates/MD_god_of_war.txt`

#### Composição da Divisão:
**Regimentos de Linha:**
- **15x** Forças de Operações Especiais (`Special_Forces`)

**Companhias de Suporte:**
- **1x** Batalhão de Apoio ao Serviço de Combate (`combat_service_support_company`)
- **1x** Heavy Engineer Company (`H_Engi_Comp`)
- **1x** Ranger Recce Platoon (`L_Ranger_Recce_Comp`)
- **1x** Tank Platoon (`armor_Comp`)
- **1x** Attack Helicopter Flight (`attack_helo_comp`)

#### Estatísticas Consolidadas da Divisão:
| Mão de Obra Total | Largura de Combate (CW) | Pontos de Vida (HP) | Organização Média | Consumo de Suprimento | Supressão Total | Peso Total |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **3.640 homens** | **79** | **321.0** | **31.1** | **0.0** | **18.0** | **9.3** |

#### Total de Equipamentos Requeridos para Mobilização Completa:
| Equipamento Requerido | Nome Técnico | Quantidade Necessária | Função Militar / Notas |
| :--- | :--- | :---: | :--- |
| **Armas Leves (Small Arms / Fuzis de Assalto)** | `infantry_weapons_type` | **6.580 un.** | Fuzis, carabinas, metralhadoras leves e equipamentos individuais da infantaria. |
| **Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas)** | `cnc_equipment_type` | **400 un.** | Rádios táticos digitais, computadores de bordo e terminais de comunicação de batalha. |
| **Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet)** | `L_AT_Equipment` | **308 un.** | Lança-mísseis antitanque portáteis operados pela infantaria a pé. |
| **Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla)** | `AA_Equipment` | **154 un.** | Mísseis antiaéreos portáteis disparados do ombro para defesa antiaérea aproximada. |
| **Veículos Utilitários Leves (4x4 / Jeeps / Humvees)** | `util_vehicle_type` | **50 un.** | Veículos leves de transporte tático, ligação e mobilidade de infantaria leve/milícia. |
| **Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2)** | `medium_tank_chassis` | **12 un.** | Tanques de guerra com blindagem composta e canhões de alto calibre (120/125mm). |
| **Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator)** | `heavy_tank_chassis` | **4 un.** | Helicópteros dedicados a apoio de fogo aéreo aproximado e destruição de blindados. |

---

## 8. Templates Históricos das Grandes Potências (Start Date 2000)

Nesta seção são catalogados os templates reais com os quais as grandes nações começam o jogo em 1º de Janeiro de 2000.

### 8.1 Exército Brasileiro (Brasil — `BRA_2000_nsb.txt`)

O Exército Brasileiro no Millennium Dawn possui uma estrutura equilibrada entre infantaria motorizada, tropas de selva, paraquedistas e brigadas blindadas de cavalaria.

#### Template: **Brig. Operacoes Especiais**

- **Total de Homens (Manpower):** 400 homens
- **Largura de Combate (CW):** 10
- **HP Total:** 40.0 | **Org Média:** 35.0

**Estrutura Organizacional:**
- **Regimentos:** 2x Forças de Operações Especiais

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **800** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **40** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **40** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **20** |


#### Template: **Brigada Inf. Para-quedista**

- **Total de Homens (Manpower):** 960 homens
- **Largura de Combate (CW):** 15
- **HP Total:** 69.0 | **Org Média:** 29.2

**Estrutura Organizacional:**
- **Regimentos:** 3x Infantaria Aerotransportada, 1x Artillery Battery, 1x SP Anti-Air Battery
- **Suporte Divisional:** 1x Engineer Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **1.020** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **108** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **60** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **42** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **30** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **18** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **18** |


#### Template: **Brigada Inf. Motorizada**

- **Total de Homens (Manpower):** 1.240 homens
- **Largura de Combate (CW):** 24
- **HP Total:** 94.8 | **Org Média:** 31.0

**Estrutura Organizacional:**
- **Regimentos:** 4x Infantaria Motorizada, 1x Artillery Battery, 1x Infantaria Mecanizada
- **Suporte Divisional:** 1x SP Anti-Air Platoon, 1x Engineer Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **1.120** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **132** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **122** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **96** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **96** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **20** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **18** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |


#### Template: **Brigada de Infantaria de Selva**

- **Total de Homens (Manpower):** 920 homens
- **Largura de Combate (CW):** 15
- **HP Total:** 80.8 | **Org Média:** 37.6

**Estrutura Organizacional:**
- **Regimentos:** 4x Infantaria Leve, 1x Artillery Battery

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **800** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **98** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **80** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **80** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **24** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **18** |


#### Template: **Comando Aviacao Exercito**

- **Total de Homens (Manpower):** 800 homens
- **Largura de Combate (CW):** 12
- **HP Total:** 80.0 | **Org Média:** 46.0

**Estrutura Organizacional:**
- **Regimentos:** 4x Infantaria Aerotransportada

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **1.200** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **80** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **80** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **40** |


#### Template: **Brigada Inf. Leve**

- **Total de Homens (Manpower):** 1.000 homens
- **Largura de Combate (CW):** 17
- **HP Total:** 83.8 | **Org Média:** 35.2

**Estrutura Organizacional:**
- **Regimentos:** 1x Infantaria Mecanizada, 3x Infantaria Leve, 1x Artillery Battery
- **Suporte Divisional:** 1x Engineer Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **880** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **106** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **76** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **76** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **36** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **20** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **18** |


#### Template: **Brigada Inf. Leve (Aeromovel)**

- **Total de Homens (Manpower):** 920 homens
- **Largura de Combate (CW):** 14
- **HP Total:** 86.0 | **Org Média:** 37.8

**Estrutura Organizacional:**
- **Regimentos:** 3x Infantaria Aerotransportada, 1x Infantaria Aerotransportada Mecanizada
- **Suporte Divisional:** 1x Artillery Platoon, 1x Engineer Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **1.220** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **94** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **68** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **38** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **20** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **12** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **6** |


#### Template: **Brig. Infantaria Mec.**

- **Total de Homens (Manpower):** 1.200 homens
- **Largura de Combate (CW):** 25
- **HP Total:** 87.8 | **Org Média:** 28.2

**Estrutura Organizacional:**
- **Regimentos:** 5x Infantaria Mecanizada, 1x Artillery Battery
- **Suporte Regimental:** 1x Armored Recce Platoon
- **Suporte Divisional:** 1x SP Anti-Air Platoon, 1x Heavy Engineer Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **1.040** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **132** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **100** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **80** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **80** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **50** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **18** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **8** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **4** |


#### Template: **Brig. Cavalaria Blindada**

- **Total de Homens (Manpower):** 1.480 homens
- **Largura de Combate (CW):** 40
- **HP Total:** 113.2 | **Org Média:** 24.7

**Estrutura Organizacional:**
- **Regimentos:** 4x Tank Company, 5x Infantaria Mecanizada, 1x SP Artillery Battery
- **Suporte Regimental:** 1x Armored Recce Platoon
- **Suporte Divisional:** 1x SP Anti-Air Platoon

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **840** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **208** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **100** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **96** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **80** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **80** |
| Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) (`medium_tank_artillery_chassis`) | **18** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **12** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **8** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |


#### Template: **1 Brigada Infantaria Selva**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **16 Brigada Infantaria Selva**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **23 Brigada Infantaria Selva**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **3 Brig. Inf. Motorizada**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **8 Brig. Inf. Motorizada**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **10 Brig. Inf. Motorizada**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **14 Brig. Inf. Motorizada**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **12 Brig. Inf. Leve (Aeromovel)**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **1 Brig. Infantaria Mec.**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: ** 3 Brig. Infantaria Mec.**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **5 Brig. Cavalaria Blindada**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


#### Template: **M40**

- **Total de Homens (Manpower):** 0 homens
- **Largura de Combate (CW):** 0
- **HP Total:** 0.0 | **Org Média:** 0.0

**Estrutura Organizacional:**
- **Regimentos:** Nenhum

**Equipamentos Totais Requeridos:**


### 8.2 Forças Armadas dos Estados Unidos (USA — `USA_2000_nsb.txt`)

Os Estados Unidos contam com brigadas de combate (BCT) altamente tecnológicas, dependentes de blindados Stryker, Bradleys (IFV), tanques Abrams (MBT) e vasta rede C&C digital.

#### Template: **Infantry Brigade**

- **Total de Homens (Manpower):** 4.220 homens
- **Largura de Combate (CW):** 60
- **HP Total:** 233.6 | **Org Média:** 28.4

**Estrutura Organizacional:**
- **Regimentos:** 11x Infantaria Motorizada, 3x Artillery Battery
- **Suporte Regimental:** 3x Weapons Company, 2x Combat Engineer Company, 1x SP Anti-Air Platoon, 1x Motorized Recce Platoon, 1x SP Rocket Platoon
- **Suporte Divisional:** 1x Heavy Engineer Company, 1x Batalhão de Apoio ao Serviço de Combate, 1x Military Police Detachment, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **4.010** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **664** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **412** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **258** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **228** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **54** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |
| Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS) (`medium_tank_rocket_chassis`) | **6** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **4** |


#### Template: **Stryker Brigade**

- **Total de Homens (Manpower):** 3.640 homens
- **Largura de Combate (CW):** 64
- **HP Total:** 213.6 | **Org Média:** 27.3

**Estrutura Organizacional:**
- **Regimentos:** 12x Infantaria Mecanizada, 3x Artillery Battery
- **Suporte Regimental:** 1x Armored Recce Platoon, 2x Combat Engineer Company, 1x SP Anti-Air Platoon, 2x SP Rocket Platoon
- **Suporte Divisional:** 1x Heavy Engineer Company, 1x Batalhão de Apoio ao Serviço de Combate, 1x Military Police Detachment, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **3.240** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **612** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **240** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **192** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **192** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **190** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **54** |
| Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS) (`medium_tank_rocket_chassis`) | **12** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **8** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **4** |


#### Template: **Mechanized Brigade (APC)**

- **Total de Homens (Manpower):** 3.880 homens
- **Largura de Combate (CW):** 76
- **HP Total:** 216.6 | **Org Média:** 24.0

**Estrutura Organizacional:**
- **Regimentos:** 9x Infantaria Mecanizada, 6x Tank Company, 3x Artillery Battery
- **Suporte Regimental:** 1x Armored Recce Platoon, 2x Combat Engineer Company, 1x SP Anti-Air Platoon, 2x SP Rocket Platoon
- **Suporte Divisional:** 1x Heavy Engineer Company, 1x Batalhão de Apoio ao Serviço de Combate, 1x Military Police Detachment, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **2.760** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **708** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **190** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **180** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **148** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **144** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **144** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **54** |
| Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS) (`medium_tank_rocket_chassis`) | **12** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **8** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |


#### Template: **Armored Infantry Brigade**

- **Total de Homens (Manpower):** 3.640 homens
- **Largura de Combate (CW):** 79
- **HP Total:** 202.9 | **Org Média:** 22.7

**Estrutura Organizacional:**
- **Regimentos:** 6x Infantaria Blindada, 6x Tank Company, 3x Infantaria Mecanizada, 3x SP Artillery Battery
- **Suporte Regimental:** 1x Armored Recce Platoon, 2x Combat Engineer Company, 1x SP Anti-Air Platoon, 2x SP Rocket Platoon
- **Suporte Divisional:** 1x Heavy Engineer Company, 1x Batalhão de Apoio ao Serviço de Combate, 1x Military Police Detachment, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **2.520** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **684** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **148** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **136** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **120** |
| Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) (`medium_tank_flame_chassis`) | **120** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **84** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **60** |
| Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) (`medium_tank_artillery_chassis`) | **54** |
| Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS) (`medium_tank_rocket_chassis`) | **12** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **8** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |


#### Template: **Armored Brigade**

- **Total de Homens (Manpower):** 3.120 homens
- **Largura de Combate (CW):** 63
- **HP Total:** 148.9 | **Org Média:** 20.8

**Estrutura Organizacional:**
- **Regimentos:** 3x Infantaria Blindada, 6x Tank Company, 2x Infantaria Mecanizada, 3x SP Artillery Battery
- **Suporte Regimental:** 1x Armored Recce Platoon, 2x SP Rocket Platoon, 2x Combat Engineer Company, 1x SP Anti-Air Platoon
- **Suporte Divisional:** 1x Heavy Engineer Company, 1x Batalhão de Apoio ao Serviço de Combate, 1x Military Police Detachment, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **2.000** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **632** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **148** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **136** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **68** |
| Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) (`medium_tank_flame_chassis`) | **60** |
| Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) (`medium_tank_artillery_chassis`) | **54** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **50** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **40** |
| Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS) (`medium_tank_rocket_chassis`) | **12** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **8** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |


#### Template: **Air Assault Brigade**

- **Total de Homens (Manpower):** 3.140 homens
- **Largura de Combate (CW):** 42
- **HP Total:** 124.2 | **Org Média:** 28.7

**Estrutura Organizacional:**
- **Regimentos:** 9x Infantaria de Assalto Aéreo, 3x Artillery Battery
- **Suporte Regimental:** 3x Weapons Company, 2x Combat Engineer Company, 1x Infantry Recce Platoon
- **Suporte Divisional:** 1x Heavy Engineer Company, 1x Helicopter Combat Service Support Squadron, 1x SP Anti-Air Platoon, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **3.450** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **464** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **184** |
| Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip) (`heavy_tank_amphibious_chassis`) | **164** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **148** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **77** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **54** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **4** |


#### Template: **Airborne Brigade**

- **Total de Homens (Manpower):** 3.460 homens
- **Largura de Combate (CW):** 50
- **HP Total:** 194.6 | **Org Média:** 29.5

**Estrutura Organizacional:**
- **Regimentos:** 9x Infantaria Aerotransportada Motorizada, 3x Artillery Battery
- **Suporte Regimental:** 3x Weapons Company, 2x Combat Engineer Company, 1x Motorized Recce Platoon
- **Suporte Divisional:** 1x Engineer Company, 1x Batalhão de Apoio ao Serviço de Combate, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **3.250** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **504** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **352** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **128** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **98** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **54** |


#### Template: **Marine Expeditionary Unit**

- **Total de Homens (Manpower):** 1.040 homens
- **Largura de Combate (CW):** 14
- **HP Total:** 69.6 | **Org Média:** 27.9

**Estrutura Organizacional:**
- **Regimentos:** 3x Infantaria Motorizada de Fuzileiros
- **Suporte Regimental:** 1x Heavy Mechanized Recce Platoon, 1x Tank Platoon
- **Suporte Divisional:** 1x Artillery Platoon, 1x Engineer Company, 1x Helicopter Combat Service Support Squadron

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **800** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **130** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **72** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **64** |
| Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW) (`H_AT_Equipment`) | **34** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **34** |
| Helicópteros de Transporte Tático (Black Hawk / Mi-8 Hip) (`heavy_tank_amphibious_chassis`) | **20** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **8** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **6** |
| Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) (`medium_tank_flame_chassis`) | **4** |


### 8.3 Forças Terrestres Russas (Rússia — `SOV_2000_nsb.txt`)

A doutrina russa foca em brigadas de fuzileiros motorizados (BTR e BMP), regimentos pesados de tanques (T-72/T-80) e regimentos autônomos de VDV (aerotransportados).

#### Template: **Motor Rifle Brigade**

- **Total de Homens (Manpower):** 3.560 homens
- **Largura de Combate (CW):** 68
- **HP Total:** 223.9 | **Org Média:** 24.5

**Estrutura Organizacional:**
- **Regimentos:** 6x Infantaria Mecanizada, 3x Infantaria Motorizada, 3x Infantaria Blindada, 1x Tank Company, 1x SP Anti-Air Battery, 1x SP Rocket Battery, 1x SP Artillery Battery
- **Suporte Regimental:** 3x SP Artillery Platoon, 3x Armored Recce Platoon, 1x Tank Platoon, 1x SP Anti-Air Platoon
- **Suporte Divisional:** 1x Batalhão de Apoio ao Serviço de Combate, 1x Heavy Engineer Company, 1x SP Rocket Platoon, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **2.920** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **552** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **192** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **188** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **174** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **120** |
| Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) (`medium_tank_flame_chassis`) | **60** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **36** |
| Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) (`medium_tank_artillery_chassis`) | **36** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **24** |
| Lança-Foguetes Múltiplos Autopropulsados (SP MLRS / BM-21 / HIMARS) (`medium_tank_rocket_chassis`) | **24** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **24** |


#### Template: **Motor Rifle Regiment (BTR)**

- **Total de Homens (Manpower):** 2.600 homens
- **Largura de Combate (CW):** 44
- **HP Total:** 144.7 | **Org Média:** 23.7

**Estrutura Organizacional:**
- **Regimentos:** 6x Infantaria Mecanizada, 1x Tank Company, 1x SP Anti-Air Battery, 1x SP Artillery Battery, 1x Infantaria Motorizada
- **Suporte Regimental:** 3x SP Artillery Platoon, 2x Armored Recce Platoon, 1x Tank Platoon
- **Suporte Divisional:** 1x Batalhão de Apoio ao Serviço de Combate, 1x Heavy Engineer Company, 1x SP Anti-Air Platoon, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **2.120** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **444** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **136** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **120** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **116** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **116** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **36** |
| Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) (`medium_tank_artillery_chassis`) | **36** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **24** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **16** |


#### Template: **Motor Rifle Regiment (BMP)**

- **Total de Homens (Manpower):** 2.360 homens
- **Largura de Combate (CW):** 44
- **HP Total:** 132.7 | **Org Média:** 22.0

**Estrutura Organizacional:**
- **Regimentos:** 6x Infantaria Blindada, 1x Tank Company, 1x SP Anti-Air Battery, 1x SP Artillery Battery, 1x Infantaria Motorizada
- **Suporte Regimental:** 3x SP Artillery Platoon, 2x Armored Recce Platoon, 1x Tank Platoon
- **Suporte Divisional:** 1x Batalhão de Apoio ao Serviço de Combate, 1x Heavy Engineer Company, 1x SP Anti-Air Platoon, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **1.880** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **420** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **136** |
| Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) (`medium_tank_flame_chassis`) | **120** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **92** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **56** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **36** |
| Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) (`medium_tank_artillery_chassis`) | **36** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **24** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **16** |


#### Template: **Tank Regiment**

- **Total de Homens (Manpower):** 2.120 homens
- **Largura de Combate (CW):** 40
- **HP Total:** 97.7 | **Org Média:** 18.9

**Estrutura Organizacional:**
- **Regimentos:** 3x Infantaria Blindada, 4x Tank Company, 1x SP Anti-Air Battery, 1x SP Artillery Battery
- **Suporte Regimental:** 3x SP Artillery Platoon, 2x Armored Recce Platoon
- **Suporte Divisional:** 1x Batalhão de Apoio ao Serviço de Combate, 1x Heavy Engineer Company, 1x SP Anti-Air Platoon, 1x Maintenance Company, 1x Communications Company

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **1.320** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **428** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **116** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **100** |
| Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) (`medium_tank_flame_chassis`) | **60** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **36** |
| Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) (`medium_tank_artillery_chassis`) | **36** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **24** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **18** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **16** |


#### Template: **VDV Brigade**

- **Total de Homens (Manpower):** 2.400 homens
- **Largura de Combate (CW):** 49
- **HP Total:** 135.5 | **Org Média:** 25.9

**Estrutura Organizacional:**
- **Regimentos:** 6x Infantaria Aerotransportada Blindada, 3x Infantaria Aerotransportada Mecanizada, 1x Artillery Battery, 2x SP Anti-Air Battery
- **Suporte Divisional:** 1x Batalhão de Apoio ao Serviço de Combate, 1x Maintenance Company, 1x Communications Company, 1x Heavy Engineer Company, 1x Artillery Platoon

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **2.040** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **400** |
| Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) (`medium_tank_flame_chassis`) | **120** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **116** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **60** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **60** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **60** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **36** |
| Artilharia Rebocada (Towed Howitzers / M777 / D-30) (`artillery_equipment`) | **24** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **4** |


#### Template: **Naval Infantry Brigade**

- **Total de Homens (Manpower):** 2.460 homens
- **Largura de Combate (CW):** 51
- **HP Total:** 178.0 | **Org Média:** 25.1

**Estrutura Organizacional:**
- **Regimentos:** 7x Infantaria Mecanizada de Fuzileiros, 1x Infantaria Blindada de Fuzileiros, 3x Tank Company, 1x Light Tank Company
- **Suporte Regimental:** 2x Attack Helicopter Flight, 1x Armored Recce Platoon, 3x SP Artillery Platoon
- **Suporte Divisional:** 1x Heavy Engineer Company, 1x Batalhão de Apoio ao Serviço de Combate, 1x SP Anti-Air Platoon

**Equipamentos Totais Requeridos:**
| Equipamento Requerido | Quantidade |
| :--- | :---: |
| Armas Leves (Small Arms / Fuzis de Assalto) (`infantry_weapons_type`) | **1.900** |
| Equipamentos de Comando e Controle (C&C / Rádios / Redes Táticas) (`cnc_equipment_type`) | **376** |
| Blindados de Transporte de Tropas (APC / BTR / M113 / Stryker) (`medium_tank_amphibious_chassis`) | **140** |
| Mísseis Antitanque Leves (ATGM Portáteis / Javelin / Kornet) (`L_AT_Equipment`) | **124** |
| Mísseis Antitanque Pesados Montados (Heavy ATGM / TOW) (`H_AT_Equipment`) | **80** |
| Carros de Combate Principais (MBT / Abrams / T-90 / Leopard 2) (`medium_tank_chassis`) | **76** |
| Veículos Utilitários Leves (4x4 / Jeeps / Humvees) (`util_vehicle_type`) | **74** |
| Sistemas Antiaéreos Portáteis (MANPADS / Stinger / Igla) (`AA_Equipment`) | **62** |
| Caça-Tanques / Blindados de Reconhecimento sobre Rodas (Centauro / AMX-10RC) (`medium_tank_destroyer_chassis`) | **32** |
| Veículos de Combate de Infantaria (IFV / BMP / Bradley / Marder) (`medium_tank_flame_chassis`) | **20** |
| Artilharia Autopropulsada (SPG / M109 / 2S19 Msta-S) (`medium_tank_artillery_chassis`) | **18** |
| Helicópteros de Ataque (AH-64 Apache / Ka-52 Alligator) (`heavy_tank_chassis`) | **8** |
| Defesa Antiaérea Autopropulsada (SPAAG / Tunguska / Gepard) (`medium_tank_aa_chassis`) | **6** |


## 9. Guia Estratégico de Composição e Meta de Divisões no Millennium Dawn

### 9.1 Largura de Combate (Combat Width) Recomendada

No Millennium Dawn, os terrenos possuem larguras de combate específicas para guerra moderna. Os melhores patamares de largura para templates são:

- **20 a 24 de Largura (Brigadas Padrão):** Ideal para preenchimento de frente, defesa territorial e operações em terrenos montanhosos, urbanos ou selva.
- **35 a 42 de Largura (Divisões de Ruptura / Choque):** Perfeitas para divisões blindadas e mecanizadas atacando em planícies e colinas, maximizando a concentração de poder de fogo antes de atingir saturação de frente.

### 9.2 O Dilema APC vs. IFV

- **APC (`Mech_Inf_Bat`):** Mais barato industrialmente, consome menos aço e eletrônicos, fornece boa organização e mobilidade protegida. Excelente para segurar a linha e acompanhar divisões mecanizadas econômicas.
- **IFV (`Arm_Inf_Bat`):** Veículos como o Bradley ou BMP fornecem um ataque pesado (Hard Attack) e perfuração (Piercing) massivos, além de bônus contra infantaria com canhões rápidos de 30mm. Essencial para divisões de ponta de lança ofensivas.

### 9.3 O Papel Crucial do Regimental Support

- As companhias de suporte regimental (`regimental_support`) têm **largura de combate zero (CW: 0)**. Isso permite que você agregue reconhecimento blindado, defesa antiaérea (MANPADS/SPAAG) e artilharia de foguetes sem inflar a largura de combate da sua divisão!
- **Regra de Ouro:** Toda divisão de ataque deve ter suporte de reconhecimento (`armor_Recce_Comp` ou `Mot_Recce_Comp`) e suporte de manutenção para reduzir as perdas por atrito de equipamentos caríssimos como MBTs e IFVs.

### 9.4 Gestão da Produção de Equipamentos C&C e Mísseis

- O recurso mais subestimado pelos jogadores no MD são os **Equipamentos de Comando e Controle (C&C)** e os **Mísseis Antitanque (ATGM)**.
- Se suas fábricas militares não produzirem rádios C&C suficientes, a organização das suas divisões desmoronará em combate prolongado, e sem ATGMs suas divisões serão facilmente atropeladas por blindados inimigos.

---

*Documento gerado automaticamente a partir da extração dos arquivos de definição de unidades, equipamentos, localização e templates da pasta oficial do mod Millennium Dawn.*