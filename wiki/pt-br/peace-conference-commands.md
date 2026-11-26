# Comandos da conferência de paz

Comandos de console para sair de uma conferência de paz cuja janela travou.

**Estado:** Implementado, não testado. O plugin carrega e fica ativo nas execuções de verificação, mas a documentação não tem registro de uma execução em que os comandos tenham sido usados em uma conferência travada.

**Requisitos**
- O plugin `peace-safeguard` está sempre ativo; ele não muda nada se você não digitar um comando.
- Single player.

## Como usar
1. Abra o console do jogo.
2. A janela da conferência não responde: digite `mk_pc_exit`. Isso marca o seu país como pronto, o mesmo que Confirmar e Sair.
3. Se for a sua vez e você só quer pular: digite `mk_pc_pass`.
4. Para ver o estado da conferência, digite `mk_pc_status`. Os detalhes vão para o arquivo de registro do jogo, não para a tela.
5. Se a conferência travou depois de você digitar `ai` (IA desligada), digite `ai` de novo para religar a IA.

Se não houver conferência aberta, o jogo responde "no peace conference is active".

## Como funciona
Os três comandos agem sobre a conferência que está aberta. Um pequeno observador escreve o estado da janela da conferência no registro a cada poucos segundos enquanto ela está aberta.

## Dicas e erros comuns
- Não digite `ai` durante uma conferência: isso pode travar a janela.
- Digite o comando só quando o console estiver com o foco.

## Ainda não ativo / limites conhecidos
- Só o país do jogador é afetado. Não testado em multiplayer, e não suportado.

## Comandos de console
| Comando | O que faz |
|---|---|
| `mk_pc_exit` | Marca o seu país como pronto na conferência de paz ativa (o mesmo que Confirmar e Sair). |
| `mk_pc_pass` | Passa a vez do seu país na conferência de paz ativa. |
| `mk_pc_status` | Registra o estado da conferência de paz ativa. |
