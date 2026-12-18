# Proton Studio — Native Preview 02

Interface nativa C++ baseada no tema cinza da Proton original e seus painéis (hierarquia, toolbar, inspector, assets e console).
OpenGL ES 2.0, NativeActivity, ARM64 + ARMv7, Android API 24+.
Sem código Java ou WebView. Fonte Liberation Sans rasterizada em atlas antialiasing (licença em FONT-LICENSE.txt).

- Projetos locais, criação, salvamento e reabertura.
- Editor 3D, 4 primitivas, câmera orbital, pinça, foco, seleção, grid e gizmo.
- Inspector de posição/rotação/escala, ajustes por toque e arraste, material, visibilidade e gravidade.
- Undo/redo, duplicação/remoção, console de eventos, Play com gravidade experimental.
- Projeto e formato de cena independentes da Preview 28. Ainda não inclui scripts, importação de malhas, animação/skeleton, exportador, física completa ou renderização avançada.
- Package novo para instalar junto à Preview 01 (a chave de teste anterior não foi retida).

Build: Android SDK 35 + Build Tools 35.0.0, NDK 27, JDK 17, bash.
`bash native-new/build.sh`
