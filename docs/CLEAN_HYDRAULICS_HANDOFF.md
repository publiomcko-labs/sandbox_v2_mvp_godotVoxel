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
- [~] Interface geométrica SDF implementada localmente; otimização e certificação pendentes.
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

## Estado atual — 2026-12-18

Alterações SDF ainda locais, sem commit: novo `godot/scripts/hydraulics/geometry_query.gd` (RefCounted) e integração em `godot/scripts/v3_runtime.gd`. Não presumir que o código experimental está no GitHub.

- Interface: configure(terrain, revision), sample(world_position), on_terrain_edited, get_statistics. Estados UNKNOWN=0, SOLID=1, FREE=2. Conversão world→local; AABB de 2³ voxels via is_area_editable; get_voxel_f_interpolated; SDF <= 0 sólido. Revisão atualizada pelo sinal terrain_edited. Sem cache.
- Runtime: preload e instância GEOMETRY_QUERY, configure em _ready após last_revision, conexão ao sinal; diagnóstico HYD_EDIT antes/depois em submit_brush; F8 chama benchmark_batch(player.global_position).
- Testes locais: sinais SDF coerentes em cavernas e terreno; 33 edições com atualização imediata de SDF/revisão; ponto distante UNKNOWN; fronteira subvoxel X=143, 29 UNKNOWN recuperados após streaming, 36 valores anteriores idênticos. Revisão não basta para controlar disponibilidade. Contrato interno de is_area_editable ainda não verificado.
- Benchmark original: 50 mil consultas, ~61,24 µs/consulta. Medição de componentes posterior: 473,87 ms/10 mil, disponibilidade 2,69 ms, interpolação 450,13 ms (~95%). Migrar apenas GDScript para C++ não resolve necessariamente.
- Protótipo benchmark_batch: VoxelBuffer 21×21×26, origem floor(local_origin)+(0,-10,0), copy apenas SDF (1 << CHANNEL_SDF), sem metadata; 10 mil pontos com fração (0.25,0.5,0.75); _interpolate_buffer lê oito cantos via get_voxel_f e interpola trilinearmente. Com depth=1: 24,91 ms vs 448,07 ms (~18x), erro máximo 0,0131738633, médio 0,0053335111, 7626 erros >1e-4 e 1 divergência SOLID/FREE por rodada, reproduzidos 3 vezes. Desempenho aprovado, precisão reprovada.
- Última instrução ao usuário: em benchmark_batch, inserir buffer.set_channel_depth(VoxelBuffer.CHANNEL_SDF, VoxelBuffer.DEPTH_32_BIT) antes de buffer.create; repetir F8 três vezes. Resultado ainda não recebido; quantização é hipótese, não causa comprovada.
- Logs: executar Godot com --log-file "$PWD\hydraulics_test.log"; extrair com Select-String -Path .\hydraulics_test.log -Pattern "HYD_BATCH". Não versionar logs.

## Próxima ação

Receber resultado do buffer 32 bits; confirmar profundidade efetiva, equivalência (erro máximo <=1e-4, zero divergências de sinal) e ganho preliminar >=10x. Se falhar, investigar semântica da cópia, profundidade original, escala/quantização e interpolação no código fixado do Voxel Tools. Verificar contrato de disponibilidade e reutilização seletiva de soluções geométricas anteriores antes de certificar a interface. Não introduzir cache persistente, líquidos ou commit de código experimental até fechar os controles. Fornecer funções completas para edição manual, evitando erros de indentação. Após validação, limpar diagnósticos temporários, atualizar este documento e orientar commit local.
