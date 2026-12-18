# V3 Clean Hydraulics — Handoff

## Ambiente

- Repositório: https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel
- Branch: `exp/v3-clean-hydraulics`
- Base original: `1872e5dcd8d064ffc0881d5d191e662b695f5b4d` (V3.3c).
- Baseline seco: `b1ef9bc`.
- Ambiente local: `C:\Dev\sandbox-self-godot-voxel-fluids\sandbox_v3_clean`.
- Windows, PowerShell, VS Code, Godot customizado com Voxel Tools e extensão C++.

## Objetivo

Desenvolver incrementalmente uma arquitetura hidráulica independente sobre a V3.3c, sem interferência dos mecanismos hidráulicos experimentais anteriores.

Arquitetura pretendida: reservatórios estacionários, exploradores gravitacionais sem massa, links de transferência com conservação volumétrica e representação visual desacoplada.

## Método de trabalho

- ChatGPT consulta o repositório, planeja e fornece trechos exatos de código, arquivos e instruções de alteração.
- Usuário aplica as alterações manualmente no VS Code e executa os testes locais.
- Não utilizar agente local.
- Implementar e validar uma funcionalidade por etapa.
- Reutilizar componentes anteriores seletivamente, sem importar arquiteturas hidráulicas completas.
- Preservar terreno, cavernas, geologia, materiais, edição e persistência.
- Atualizar este handoff após cada etapa concluída.

## Progresso

- [x] Clonar V3.3c e criar branch independente.
- [x] Compilar dependências e DLL nativa.
- [x] Executar baseline original.
- [x] Desativar oceano A5, flutuação, arrasto, correntes e natação.
- [x] Validar inicialização, edição, persistência e encerramento do baseline seco.
- [ ] Implementar interface geométrica SDF.
- [ ] Definir domínio e certificação de reservatórios.
- [ ] Implementar armazenamento volumétrico e conservação de massa.
- [ ] Implementar explorador gravitacional.
- [ ] Implementar links de transferência.
- [ ] Implementar representação visual.
- [ ] Validar integração e desempenho.

Etapas futuras são preliminares e devem ser detalhadas antes da implementação.

## Execução local

Compilação inicial:

`powershell -ExecutionPolicy Bypass -File .\scripts\bootstrap-windows.ps1`

Execução:

`.\.tools\godot.exe --path godot --rendering-method gl_compatibility res://scenes/v3_caves_main.tscn`

Preservar os objetos compilados e utilizar builds incrementais. O bootstrap original limita o paralelismo a `-j4`; otimização pendente.

## Restrições e pendências

- Voxel Tools deve permanecer como autoridade geométrica.
- Geometria desconhecida não deve ser interpretada como espaço livre.
- Não importar runtime hidráulico RPL, Hybrid ou ED-DFL.
- Não modificar checkpoints históricos.
- O custo elevado da geração de cavernas permanece uma limitação conhecida.
- Baseline quantitativo de desempenho ainda não estabelecido.
- Testes históricos específicos do A5 não foram requalificados para o ambiente seco.

## Próxima ação

Inspecionar a interface SDF existente na V3.3c e as soluções geométricas desenvolvidas nas branches posteriores. Selecionar os componentes reutilizáveis e implementar exclusivamente a camada de consulta geométrica, sem introduzir líquidos.