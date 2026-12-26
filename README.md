# SkyDodgeLE v0.6

Plugin SKSE **script-free** para **Skyrim LE (1.9.32.0, SKSE 1.7.3, Win32/x86)** com **menu KHA-OS API v2 completo** (D3D9 puro sincronizado com o tema do `KHAOS.dll`), suporte a **TUDM real**, **TK Dodge**, **DMCO**, **Dodge for All**, **Orbit Dodge And Attack** e **Super Dodge** (troca dinâmica de perfil), **zero restauração de HP**.

## Workflows no GitHub (sem push automático)

Ambos usam `on: workflow_dispatch:` (rode manualmente na aba **Actions**):
- `.github/workflows/build-KHA_OS.yml` -> gera `SkyDodgeLE-KHA_OS`
- `.github/workflows/build-MCM.yml` -> vertente SkyUI / MCM

## Hooks e exports incluídos

- **Exports KHA-OS API v2** (`src/exports.def`): `KHAOS_Query`, `KHAOS_SetHosted`, `KHAOS_ToggleMenu`, `KHAOS_IsMenuOpen`, `KHAOS_RenderFrame`, `KHAOS_ProcessWndProc`.
- **`NotifyAnimationGraph`**: chamada direta em `holder = (UInt8*)actor + 0x20`, vtable slot `1`.
- **`BSAnimationGraphEvent`**: hook no slot `0x010D2008` do player (`TKDodgeStop`, `DodgeStop`, `DfA_DodgeStop`, `TUDM_DodgeStop`).
- **`HandleHealthDamage` (`0x006E4700`)**: assinatura verificada na carga para imunidade pré-hit (`iFrameMode = 0`).
- **Loop por frame**: acionado via `KHAOS_RenderFrame` / hook `Present` D3D9.
