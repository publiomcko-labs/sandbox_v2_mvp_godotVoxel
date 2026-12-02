# Sandbox V3 — RPL3: avaliação humana do fluxo (1x / 10x)

**Estado:** `HOLD_HUMAN_FLOW_REVIEW` em 2026-12-02. Aceite humano **não emitido**. Experimento exclusivo de `exp/v3-reservoir-parcels`; sem promoção para DFL, `main` ou persistência de fluidos.

## Identidade do candidato aprovado automaticamente

- Fonte nativa: `e2d6738eb4b4c42cc4d5b9428edba4605412d8e3`.
- Native + GCC/MSVC/GPU: [Action 46858689150](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46858689150); artefato Native `15592494955`.
- DLL SHA-256: `CD8BFA72087EA5644684BACE3B4EBF7D91455925E35EDD7E7C2052CE8C8C7918`.
- Godot SHA-256: `4AA32DE020EF9AEA9FD9BF5A3A22FA72BB55DB3DAC6BD1CF8AC45B775D7749C3`.
- GPU RPL3 1x + 10x: [Action 46860099057](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46860099057), ambos PASS, evidências `15594770201` (1x) e `15593930528` (10x). Mesmo binário nos dois modos.
- Launcher 1x + 10x: [Action 46861355075](https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel/actions/runs/46861355075), `RPL3_HUMAN_1X_PREFLIGHT_PASS` e `RPL3_HUMAN_10X_PREFLIGHT_PASS`.
- PIN normativo: [V3_4_DFL_RPL3_EVALUATION_PIN.json](V3_4_DFL_RPL3_EVALUATION_PIN.json), `AUTOMATED_PASS_READY_HUMAN` / `human_acceptance=NOT_ISSUED`.

## Execução completa — Windows PowerShell 7 (ambiente interativo com GPU)

Requisitos: Git, `gh.exe` autenticado com leitura dos Actions, PowerShell 7 (`pwsh`), conexão para bootstrap do Godot fixado e nenhuma outra instância do Godot. O launcher verifica branch, ausência de mudanças de runtime, SHA da DLL, SHA do editor e desktop interativo; falha fechado se qualquer identidade divergir.

Abra um terminal PowerShell 7 em uma pasta de trabalho, depois execute:

```powershell
git clone --branch exp/v3-reservoir-parcels --single-branch https://github.com/publiomcko-labs/sandbox_v2_mvp_godotVoxel.git sandbox-v3-rpl3
Set-Location .\sandbox-v3-rpl3
gh auth status
# Caso necessário, autentique uma única vez: gh auth login

# Pré-validação local de cada modo, sem abrir o jogo:
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl3.ps1 -PreflightOnly
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl3.ps1 -PreflightOnly -Stress10x

# Executar avaliação humana 1x:
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl3.ps1

# Encerrar a primeira sessão; executar avaliação humana isolada 10x:
pwsh -NoProfile -ExecutionPolicy Bypass -File .\scripts\launch-rpl3.ps1 -Stress10x
```

Se já houver clone limpo desta mesma branch, use-o em vez de criar outro. O launcher solicita a DLL do Action pinado via `gh`, prepara o Godot verificando hashes e cria mundos/relatórios distintos por invocação. Com `-ArtifactZip <caminho>`, pode-se fornecer um ZIP já baixado do artefato `rpl2-windows-native` em vez do `gh`.

## Critérios de revisão humana

1. Usando somente edições normais no terreno, observe emissão da margem do lago A, queda e movimento das parcelas, absorção em B, **subida de nível da mesma poça** e, quando o head realmente alcançar a boca SDF certificada, transbordamento de B e recepção em C. Não exigir transbordamento se faltar carga ou existir obstrução física.
2. Examinar contorno da superfície em margens, cavidades e reentrâncias: água deve acompanhar o terreno recortado e compartilhar material visual com o lago original, sem discos opacos ou água flutuando sobre rocha.
3. Após cessar o aporte por uma edição física válida, observar estabilização em volumes estáticos, ausência de multiplicação de microparcelas e ausência de degradação progressiva de FPS. Não confundir fluxo ainda ativo com reservatório frio.
4. Pressionar **F9** para salvar evidências com litros de cada proprietário, saídas e recepções, revisões, fases, resumos SDF e custos. Guardar também capturas da tela da margem e do reservatório. Comparar 1x e 10x em suas próprias sessões; **10x é stress hidráulico, não aceleração artificial da gravidade**.
5. Informar **PASS / FAIL** por modo, se possível anexando o relatório F9, capturas e instante/edição de eventual anomalia. Só uma avaliação humana explícita posterior libera discussão de promoção; **não iniciar DFL5, persistência, cosméticos ou benchmarks amplos** nesta revisão.

Os arquivos de cada sessão são gravados em `reports/generated/rpl3-human-<UTC>/`, incluindo `stdout.txt`, `stderr.txt`, `metadata.json` e relatórios F9. A água da RPL3 **não é persistida**; testes devem ser feitos em mundos de revisão isolados. O launcher não emite aceite humano e não altera outras branches.
