# Proton C++ Native Preview 01

Nova base independente. Android API 24+, ARM64 e ARMv7, OpenGL ES 2.0.
A Activity e o ciclo de vida são implementados em C++, usando android.app.NativeActivity.
Não há classes.dex, WebView, Java ou Kotlin no app.

- Menu de projetos locais, até 12 cenas com 48 objetos por cena.
- Editor: viewport 3D, órbita e zoom, seleção, cubo, esfera, plano e pirâmide.
- Inspector: posição, rotação, escala, cores, duplicação e exclusão.
- Play experimental com gravidade e chão; parar restaura a cena editada.
- Cena própria em arquivo local, escrita atômica.
- Não importa ainda os formatos da Proton Preview 28, não possui scripts, animação, importadores ou exportador de APK.
- Assinatura de teste gerada no build. Para atualizar futuramente, reter uma chave fixa.

Build: Android SDK 35 + Build Tools 35.0.0, NDK, JDK 17, bash.
`bash native-new/build.sh`
