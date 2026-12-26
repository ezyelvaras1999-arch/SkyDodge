# SkyDodgeLE v0.2

Plugin SKSE **script-free** para **Skyrim LE (1.9.32.0, SKSE 1.7.3, Win32/x86)** unindo o melhor de **Super Dodge (TK Dodge & DMCO in One)**, **Dodge for All**, **Orbit Dodge And Attack**, **TK Dodge RE/Redux**, **DMCO** e **TUDM**, com suporte nativo a **OAR**, **BDI** e **Keytrace LE**.

## O que mudou na v0.2

- **Build automático no GitHub Actions**: `.github/workflows/build.yml` agora clona automaticamente `https://github.com/Amelinyaa/SKSE.git` (SKSE 1.7.3) e baixa o `SimpleIni.h` — não precisa mais copiar nada para `extern/`.
- **Chamadas reais do SKSE 1.7.3 preenchidas**:
  - `InputHandler`: sink real em `InputEventDispatcher::GetSingleton()`, suporte a teclado/gamepad, Sprint tap/double-tap, *input buffer* e preservação de `m_lastDir8`.
  - `BDIInterface`: `actor->animGraphHolder.NotifyAnimationGraph` e `SetAnimationVariableBool/Int/Float` para BDI/OAR/Keytrace.
  - `DodgeController`: uso de `*g_thePlayer`, `MenuManager::IsInMenuMode()`, `actorState.IsWeaponDrawn()`, checagem/consumo de stamina via `actorValueOwner`, *multi-dodge* e troca dinâmica de perfil (`Super Dodge` style).
  - `IFrameManager`: `iFrameMode = 0` (imunidade pré-hit, sem HP restore) e `iFrameMode = 1` (`SetGhost` via flag de `TESActorBase` com watchdog).

## Observação antes do uso em jogo

O `CMakeLists.txt` já aponta para os headers do SKSE 1.7.3, mas para o primeiro build completo no GitHub pode ser necessário ajustar algum nome de método/offset menor da versão do espelho `Amelinyaa/SKSE` e adicionar o trampoline x86 de per-frame update (`PlayerCharacter::Update`) + hook pré-hit para `iFrameMode = 0`.
