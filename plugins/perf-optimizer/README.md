# Engine Performance Optimizer (`perf-optimizer`)

Plugin nativo da Clausewitz Engine para Hearts of Iron IV (macOS x86_64).

## Funcionalidades
1. **AI Hourly Time-Slicing**:
   - Intercepta `CGameState::DoAIHourlyUpdates` (`0x1007346e0`).
   - Monitora latência e dispersão de chamadas horárias de IA.
2. **Supply Graph Monitoring & Cache**:
   - Intercepta `CSupplySystem::UpdateSupply` (`0x101750a00`).
   - Registra o tempo de execução do grafo de suprimentos diário (00:00).
3. **OpenGL 2.1 Draw Call Profiling**:
   - Intercepta `Gfx_DrawIndexed` (`0x102b57550`).
   - Contabiliza chamadas de draw e primitivas submetidas à GPU.
4. **Runtime Defines Tuner**:
   - Ajusta dinamicamente na memória da engine os valores ótimos de frequência de IA e suprimento (`NAI::AI_UPDATE_ROLES_FREQUENCY_HOURS`, `NAI::AIFC_UPDATE_FREQUENCY_DAYS`, `NSupply::SUPPLY_PATH_MAX_DISTANCE`).

## Comandos de Console
- `mk_perf_stats`: Exibe estatísticas de latência de IA, tempo de suprimentos de 00:00 e métricas de draw calls.
- `mk_perf_tune [on|off|defines]`: Aplica os defines otimizados ou ativa/desativa as otimizações em tempo de execução.
- `mk_perf_async [on|off]`: Alterna o autosave assíncrono em background (desativado por padrão para evitar race condition na serialização de `COrdersGroup`/`CSubUnit` durante simulação ao vivo).
