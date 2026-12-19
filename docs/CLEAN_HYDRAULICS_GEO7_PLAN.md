# GEO-7 — disponibilidade geométrica orientada a eventos

## Escopo
Infraestrutura compartilhada GEO/DOM/SCOUT, independente de material. Preservar Voxel Tools fixado em 2ac9f5f8a8219bf499314cc0fad54ffc47df908f como baseline. Não alterar hidráulica, ledger, mods ou comportamento de streaming.

## Etapas
- GEO7-A: auditar todos os caminhos de disponibilidade LOD0, incluindo placeholders, geração sob demanda, inserção, remoção, reset, cache, mudanças de configuração e concorrência. Inspecionar bootstrap, build e distribuição do motor customizado. Definir contrato e patch reproduzível antes de modificar dependência.
- GEO7-B: implementar notificações mínimas, thread-safe, sem callbacks Godot sob locks de storage. Fila limitada, consolidação e overflow fail-closed; autoridade de disponibilidade continua is_area_editable. Não presumir que presença de bloco implica disponibilidade.
- GEO7-C: integrar consumidor main-thread e registro de dependências, com invalidação imediata ou bloqueio conservador durante backlog; revalidação SDF antes de recertificação. Sem polling ocioso. Tratar reset e encerramento.
- GEO7-D: build incremental do motor customizado, verificar API e compatibilidade da extensão; preservar binário baseline para rollback.
- GEO7-E: testes reais de carregamento com jogador parado, descarregamento, recarga mesma revisão, edição, fronteiras de bloco, overflow, reset, concorrência, cache ligado/desligado; regressões GEO afetadas e desempenho/memória. Registrar tempos, evidências e limites; não alegar orçamento compartilhado certificado sem medição.
- GEO7-F: publicar patch, instruções reproduzíveis, evidências e checkpoint após aceite do proprietário; retomar SCOUT-5B3.6.

## Evidência inicial
VoxelLodTerrain não oferece os sinais block_loaded/block_unloaded de VoxelTerrain. apply_data_block_response em terrain/variable_lod/voxel_lod_terrain.cpp insere via try_set_block; storage/voxel_data.cpp contém unload_blocks e outros caminhos de remoção; update task insere placeholders. Clipbox possui loaded_data_blocks interno, insuficiente como contrato completo. Auditoria ainda incompleta.

## Restrições
Não modificar upstream diretamente; escolher mecanismo de patch versionado após auditoria do bootstrap. Não recompilar a frio sem necessidade. Não tratar movimento do jogador como prova de disponibilidade. O observador GDScript aprovado em 83efd9e4 é protótipo focal com eventos simulados, não integração real. SCOUT permanece pausado até certificação GEO7.
