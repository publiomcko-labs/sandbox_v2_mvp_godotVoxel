# G21.1-R7 — contrato direcional de descarga (preparação)

Base d3a07be008b28a3d349f831e2dc313bc8d765782; runtime ca4da2d5e468fa543f7e1715963f5106ffaab54b. Sem ações concorrentes na consulta inicial. Focal pré-correção publicado antes de alterar native: extrai 261 pontos exatos do evento 1805 versionado, 473 pontos arredondados do F9 histórico (ZIP SHA256 c933857c0188b86e3b659ae53d1d2df6e60802c0d03de264c9cb71d36cc03be4), verifica a função de produção e reproduz publicação hidráulica com flag particulada inconsistente em domínio controlado, nove tentativas e 36 vetos. SDF UNKNOWN deliberado; nenhum terreno real inventado. Workflow CPU-only .github/workflows/g21-r7-direction-baseline.yml, GCC/MSVC. Aguardar recibo antes de publicar patch. Sem GPU, merge, pin ou fase.

## Baseline e candidato

Action 48108742363 falhou no preflight (GCC sem pwsh; MSVC F9 Vector3 serializado como string). Action 48109182284, SHA 28c63e52cb1a5d5cbbc4e537337222fbd610bc3b, MSVC job 147629173417 SUCCESS, artifact 16190057764: CAPTURED_DIRECTION_NEGATIVE_FAIL_POSITIVE_PASS; BASELINE_MISMATCH particle=1 min_birth=0 limit=123458 attempts=9 terminal_veto=36 sdf=0 remap=0; G21_DIRECTION_BASELINE_PASS. GCC job 147629173707 falhou antes de compilar por política de execução PowerShell. O novo workflow reutiliza os inputs desse artefato e roda o baseline GCC no SHA histórico pré-patch, sem repetir MSVC baseline. O Core existente deve executar seus gates completos no SHA novo pela mudança native.

Patch focal em rpl2_basins.hpp: a mesma g21_exterior_direction determina particle_route_certified em publicação e impede promoção inconsistente em refresh; crista, área, C(h), limite e massa não mudam. Retenção física pendente não vira falha de controle hidráulico. Antes da sequência de volumes, verificar existência de rota particulada e direção; se não, zero tentativas e zero build de occupancy. O caminho de topologia staged também recusa direção inválida antes de SDF. Uma tentativa local limitada usa até seis novos segmentos .025 m, nunca troca os pontos existentes nem aciona artificialmente atalho .10 m; usa g20_owner_segment, clearance .09, queda .05, pesquisa de receptor vigente, nascimento Core e pose terminal prepare_relay com travessia e exclusão do próprio B. Sem mudança de terreno, retry condicionado ao mecanismo de refresh (revisão/epoch, UNKNOWN em 20 ticks). Nenhum novo volume autorizado até o SDF provar. Ocupação real e guardas seguem no relay. Rotas previamente positivas mantêm semântica histórica de prova de nascimento e todas as guardas reais; rota nova corrigida requer provas de nascimento e terminal. Uma alternativa local já certificada pode coexistir no mesmo controle se direção e nascimento forem positivos; antigo ID e retenção preservados. 

Focal correção: os pontos capturados são reproduzíveis, mas SDF real fora da rota não existe nos recibos. Cenário 0 UNKNOWN representa ausência desse dado, não o terreno. Cenários 1/2/3 são geometria controlada (plano conhecido e variantes de rocha/UNKNOWN na extensão) e C com footprint sintético; validação usa update e remap nativos e contato/absorção Core explícitos, não simulação Human37. Não reivindicar recuperação da boca real. Workflow .github/workflows/g21-r7-direction-correction.yml; baseline histórico e Core não substituem os gates do candidato. HOLD_ORCHESTRATOR_REVIEW.

## Evidência parcial verificada do candidato e3d7646b04bfa399f058a23d1a0733ab750143a2

- [Focal 48110071360](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48110071360): GCC job 147632340896, DESKTOP-T0U6S55 SUCCESS; baseline GCC no checkout 28c63e52cb1a5d5cbbc4e537337222fbd610bc3b reproduziu 9 tentativas, 36 vetos, zero SDF, mesmo limite. ZIP [16191420087](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48110071360/artifacts/16191420087) SHA256 f2cdfb12b51b8ef0c43464b3ca97ed00fc15582820026f10553fed8539fdf2fb conferido. MSVC job 147632341311 ainda queued na consulta.
- [Structural 48110071422](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48110071422): GCC 147632340971 DESKTOP-SAFGO15 SUCCESS; MSVC 147632341646 DESKTOP-SAFGO15 SUCCESS. GCC marker G21_EXISTING_NODE_LIMIT initial=354972 final=591792 threshold=32768 visited=48074 state=PENDING_G20_DEMAND advanced=1 ledger=1. Core [48110071303](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48110071303): causal-gcc 147632341519 e causal-msvc 147632341851 in_progress, jobs dependentes não concluídos. Não declarar qualificação Core até verificar todos.
- [Baseline MSVC](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48109182284/artifacts/16190057764) ZIP SHA256 4d8bf044bccd1dacc1ee715a558d28024d3edf5e9e9abb71daf8b27ac320211e confirmado. paths.json SHA256 9052e1159dbce6849fb9bda571d1e72da9cabe1b07b2545d241839fc25686593; captured_paths.hpp SHA256 6f1200f50ab92dbc3beb4aa7ebdba41de7ae450910ae4384c7468ef6a6b560cb. Os 261 pontos coincidem com decision.jsonl seq1805 do ZIP 16186309616; os 473 com certified_path do F9 16178756563 após parse de strings. Entrada histórica pinada losslessly em G21_R7_DIRECTION_HISTORICAL_PATH.json no commit a09593a2a4edfbaf378810afe346a44bdb0df63b, sem mudança runtime. Gerar header sem ZIP com `python scripts/g21-r7-direction/extract.py evidence`; com ZIP opcional, comparar igualdade e digest do original.
- Hashes GCC runtime rpl2_basins.hpp c035ff7cd9ddff98b02fb6b7dd861f80938751fe20130c38a38a5e1be092ab7c; focal correction.cpp f108c782e616190a354836332f626616f2bc6ce0fd290618ea8dbc064bf0d7cf.

### Traço GCC (literal)

```
CAPTURED_DIRECTION_NEGATIVE_FAIL_POSITIVE_PASS
G21_DIRECTION_PENDING scenario=0 retained=123458 excess=30394 attempts=0 probes_repair=1 ledger=1
G21_DIRECTION_CONTROLLED_RELEASE appended=2 debit=500 mobile_credit=500 receiver_credit=500 ledger=1
G21_DIRECTION_PENDING scenario=2 retained=123458 excess=30394 attempts=0 probes_repair=2 ledger=1
G21_DIRECTION_PENDING scenario=3 retained=123458 excess=30394 attempts=0 probes_repair=2 ledger=1
G21_DIRECTION_CORRECTION_PASS
```

0=recorte real, SDF além da rota indisponível; 1=plano SDF/footprint controlado com dois novos segmentos de .025 m e débito B/crédito móvel/crédito C 500 L, usando contato g20_parcel_contact e absorção Core explícita (não replay); 2=rocha controlada; 3=UNKNOWN controlado. Direção inicial, crista, limite, conservação confirmados. Zero nova GPU. Nenhuma prova de continuação real em terreno. HOLD_ORCHESTRATOR_REVIEW enquanto faltam recibos MSVC focal e Core.

## Encerramento da qualificação CPU — 2026-12-08

**PASS 11/11 jobs, SHA funcional e3d7646b04bfa399f058a23d1a0733ab750143a2. HOLD_ORCHESTRATOR_REVIEW.**

| Action | Jobs aprovados | Runners |
|---|---|---|
| 48110071360 | focal GCC 147632340896; focal MSVC 147632341311 | DESKTOP-T0U6S55; DESKTOP-SAFGO15 |
| 48110071422 | structural GCC 147632340971; structural MSVC 147632341646 | DESKTOP-SAFGO15 |
| 48110071303 | causal GCC 147632341519; causal MSVC 147632341851; integrated differential 147643559575; GCC 147643559624; capacity differential 147643559739; MSVC 147643559785; previous support 147643559826 | ambos |

MSVC focal artifact [16190373063](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/48110071360/artifacts/16190373063) ZIP SHA256 78df43196c8a94c1a8c7868ea6d6145d9b3e48ffe92a07abfb22eed6a86bd74f conferido. Traço coincide com GCC nos seis marcadores: negativo FAIL/positivo PASS; limite 123458 L, excedente 30394 L, zero tentativas em cenário real sem SDF, rocha e UNKNOWN; dois segmentos adicionais de .025 m e 500 L debitados, creditados em móvel e absorvidos por C no cenário controlado, ledger exato. Hashes de inputs idênticos. Diferença SHA256 de fontes entre runners explicada e verificada por recálculo LF/CRLF do conteúdo remoto do SHA funcional: rpl2_basins.hpp LF c035ff7cd9ddff98b02fb6b7dd861f80938751fe20130c38a38a5e1be092ab7c / CRLF ed2ee80cc308cda9d1107a58f322aca44d9dcc7efe1f6c4c843975cef3faeec3; correction.cpp LF f108c782e616190a354836332f626616f2bc6ce0fd290618ea8dbc064bf0d7cf / CRLF 8554ae681ef97264aae69e252b6f639e8f5c9cc585cfbe2895bbc25f7015b110. Todos correspondem aos recibos.

Logs Core conferidos: fronteira negociada, rocha/UNKNOWN e rollback, relay exterior, rota 3D, classificação de capacidade, crescimento, merge/split regressivos e conservação passaram; os três rounds do diferencial integrado preservam ledger exato. Structural reproduziu em ambos os compiladores initial=354972 final=591792 threshold=32768 visited=48074 advanced=1 ledger=1. Diferenciais são contra os baselines históricos especificados nos workflows, não uma prova de equivalência temporal a ca4da2d5. Nenhum gate CPU solicitado pendente.

Conclusão: contrato direcional corrigido e qualificado em CPU. A continuação descarregável do terreno real permanece não demonstrada porque as novas amostras SDF não existem no recorte. A absorção controlada usa a transação nativa de remap seguida de prova de contato e absorção Core explícita; não é replay completo. Human37/GPU não executados nem autorizados neste escopo; gate real histórico continua FAIL. Sem alteração adicional de runtime ou promoção. Próxima decisão pertence ao orquestrador.
