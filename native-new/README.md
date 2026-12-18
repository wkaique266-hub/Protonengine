# Proton Preview 28 — Native C++ (migração)
Este port utiliza NativeActivity do Android, NDK C++17, EGL/OpenGL ES 2 e AImageDecoder nativo (Android 11+), sem DEX, WebView ou código Java do app. A interface usa os painéis e a paleta do projeto original.
- Cena: scene.json e assets/world.json compatíveis com o esquema Preview 28; campos desconhecidos preservados, projeto importável/exportável em ZIP, GLB avulso de Downloads; arquivos originais copiados localmente. Não executa scripts importados.
- Render: primitivas, GLB 2.0 embutidos (triângulos, material base, imagens incorporadas, TRS, hierarquia, parentesco com rotação e escala de grupos Empty, skinning CPU, interpolação de clipes LINEAR/STEP; CUBICSPLINE aproximado por linear), câmera de jogo, grid, gizmos.
- Física: passo fixo 120 Hz, gravidade, AABB, colisão por camada/máscara, restituição, colisor personalizado; mesh collider reduzido a AABB.
- Editor: projetos, hierarquia, ativos, biblioteca GLB, console, inspector, undo/redo, play/stop, seleção, escolha de objeto pai, execução dos keyframes TRS com interpolação/loop/ping-pong, importação/exportação.
- Limitações: ainda não porta Filament, PBR/shadows avançados, terreno, partículas, som, UI runtime, scripts Python/JS/C#, editor de scripts, timeline completa de keyframes, todos os modos de física; referências e campos conservados.
- Android 11+ ARM64 / ARMv7. Acesso opcional a arquivos em Downloads solicitado pela tela Importar ZIP. O app funciona sem essa permissão para projetos locais.
- Os arquivos originais de mídia são acrescentados ao APK fora do repositório de compilação. Não publicar os assets originais.
