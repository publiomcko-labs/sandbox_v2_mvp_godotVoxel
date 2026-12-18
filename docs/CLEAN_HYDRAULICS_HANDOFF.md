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

Alterações experimentais ainda locais, sem commit confirmado: godot/scripts/hydraulics/geometry_query.gd e godot/scripts/v3_runtime.gd. Não presumir que estão no GitHub.

- Interface RefCounted: configure(terrain, revision), sample(world_position), on_terrain_edited, get_statistics. UNKNOWN=0, SOLID=1, FREE=2. World→local, AABB 2³ via is_area_editable, get_voxel_f_interpolated, SDF <=0 sólido; revisão pelo sinal terrain_edited. Sem cache hidráulico próprio.
- Testes anteriores: 33 edições com atualização imediata SDF/revisão; ponto distante UNKNOWN; fronteira X=143, 29 UNKNOWN recuperados após streaming, 36 valores anteriores idênticos. Disponibilidade não depende apenas da revisão.
- Voxel Tools v1.7, commit 2ac9f5f8a8219bf499314cc0fad54ffc47df908f, confirmado em third_party.lock. Código consultado nesse commit: edition/voxel_tool_lod_terrain.cpp (is_area_editable delega a is_area_loaded, interpolação usa consultas individuais), storage/voxel_data.cpp (copy gera blocos em lote), storage/voxel_buffer.cpp/.h (SDF 16 bits normalizado e escalado). Ainda verificar detalhes de is_area_loaded e comportamento em regiões não materializadas.
- Sem cache: consulta direta ~448 ms/10 mil; lote ~24,91 ms, erro máximo 0,0131738633 e uma divergência de sinal. copy redefine profundidade 32→16 bits; teste inteiro 7016/10000 divergências de cópia, máximo 0,0152583122, interpolação direta em inteiros exata.
- Solução experimental: terrain.cache_generated_blocks = true antes de add_child(world) em _ready; HYD_CACHE enabled=true. RAM observada pelo usuário ~350 MB, sem comparação anterior. Com cache, 3 rodadas de 10 mil vértices com erro zero; lote ~16,113 ms, referência direta ~19,845 ms, erro máximo 1,2517e-6, zero divergências de sinal. Precisão aprovada apenas nas regiões testadas; custo de streaming/geração e edições com cache pendentes.
- Otimização atual benchmark_array: buffer 21×21×26, origem floor(local_origin)+(0,-10,0), copy apenas SDF sem metadata. Extrai 11466 valores via get_voxel_f para PackedFloat32Array em ordem ZXY (índice z*size.x*size.y+x*size.y+y), interpola 10000 pontos com frações fixas (0.25,0.5,0.75) em loops x,y,z, compara referência direta. Três rodadas 6,967/7,859/7,089 ms; média 7,305 ms (copy 0,050; decode 1,434; interpolação 5,821). Erro máximo 9,5367432e-7, zero erros >1e-4 e zero divergências de sinal. Ganho ~61,3x sobre referência original sem cache, ~2,72x sobre direta com cache. Benchmark não representa ainda API geral ou custo de certificação.
- F8 em _input chama geometry_query.benchmark_array(player.global_position). Funções diagnósticas anteriores benchmark_components, benchmark_batch, benchmark_integer_samples, _interpolate_buffer continuam no arquivo local; HYD_EDIT antes/depois em submit_brush. Logs locais hydraulics_test.log, não versionar.
- API disponível: VoxelBuffer.get_channel_as_byte_array, decompress_channel, get_channel_depth; depth 16=1, 32=2. Decodificação bruta não implementada; escala e detalhes de normalização devem ser verificados antes de uso.

## Próxima ação

Inspecionar estrutura da extensão C++ (native/SConstruct, registro de classes, bindings e API customizada). Planejar uma chamada nativa única para decodificação/interpolação em lote, preservando GDScript como referência. Não presumir acesso direto a classes internas do módulo via GDExtension; verificar bindings e opções de transferência de arrays. Fornecer arquivos/funções completos ou âncoras textuais exatas para edição manual, sem agente local. Usar compilação incremental e preservar objetos existentes. Comparar desempenho incluindo extração, transferência e interpolação; manter erro <=1e-4, zero divergências de sinal e UNKNOWN conservador. Validar pontos arbitrários, terreno editado, streaming e custo do cache antes de certificar a interface. Não introduzir líquidos nem cache hidráulico persistente nesta etapa. Após fechamento, limpar diagnósticos temporários, atualizar handoff e orientar commit local.
