# SkyDodgeLE

Plugin SKSE **script-free** para **Skyrim LE (1.9.32.0, SKSE 1.7.3, Win32/x86)** projetado para unir o melhor de **TK Dodge RE/Redux**, **DMCO**, **TUDM**, **Dodge for All** e **Orbit Dodge And Attack**, com compatibilidade nativa para **OAR**, **Behavior Data Injector (BDI)** e **Keytrace LE**.

## Estrutura

- `CMakeLists.txt` — build Win32 (x86), C++17, runtime estático (`/MT`).
- `.github/workflows/build.yml` — compilação automática no GitHub Actions (`windows-latest`).
- `Data/SKSE/Plugins/SkyDodgeLE.ini` — configuração completa (controles, `iFrameMode`, Orbit Dodge, Dodge Attack, BDI/Keytrace e NPC AI).
- `Data/SKSE/Plugins/SkyDodgeLE/profiles/` — perfis de eventos para `tk_dodge`, `dmco`, `tudm` e `dodge_for_all`.
- `src/` — esqueletos C++ modulares (`Config`, `BDIInterface`, `IFrameManager`, `InputHandler`, `DodgeController`, `NPCDodgeAI`, `Plugin`).

## Notas importantes

- **Sem restauração de HP**: `IFrameManager` oferece `iFrameMode = 0` (imunidade pré-hit/stagger) e `iFrameMode = 1` (`SetGhost` temporário com watchdog).
- **Locomoção 8-dir pura**: `InputHandler` preserva `m_lastDir8` na desaceleração sem rotação estilo TDM.
- **NPC AI leve**: sem ESP de IdleHack; throttling por tick, checagem de alcance real, custo de stamina por peso de armadura e blacklist por Perk/Keyword.
- **Compilação**: coloque o SDK SKSE 1.7.3 em `extern/skse/` (ou configure como submódulo Git) e `SimpleIni.h` em `extern/simpleini/` (baixado automaticamente pelo workflow).
- **Próximo passo no código**: preencher os `TODO (Skyrim LE 1.9.32.0)` de hooks/offsets fixos (`NotifyAnimationGraph`, `SetGraphVariable*`, `SetGhost`, hook pré-hit e `InputEventDispatcher`).
