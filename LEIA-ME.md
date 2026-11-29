# Proton Engine Online

## Publicação automática pelo GitHub + Netlify (recomendado)
1. Envie `index.html`, `build.py` e `netlify.toml` para a raiz de `wkaique266-hub/Protonengine`, junto ao ZIP existente (não envie a pasta externa do kit).
2. Netlify > Add new project > Import an existing project > GitHub. Escolha Protonengine e branch `main`.
3. Base directory: raiz (vazio); Build command: `python3 build.py`; Publish directory: `dist` (o netlify.toml configura isso).
4. Deploy. A cada push de um ZIP cujo nome segue `Proton_Preview41_V47_Descricao.zip`, o site é reconstruído. O build escolhe a maior versão numérica, extrai os arquivos em `dist/source`, disponibiliza os ZIPs em `dist/packages` e gera `dist/manifest.json` com SHA-256 e lista de versões.
5. Para economizar armazenamento/banda, remova ZIPs antigos do branch main ou use Releases em uma futura integração. O build atual usa ZIPs na raiz, não assets de Releases.

## Usar apenas o index
Publique o `index.html` como site estático sem comando de build. O index consulta a API pública do GitHub e baixa os ZIPs pelo raw.githubusercontent.com. Se a API falhar, indica V46 como referência, não como versão atual confirmada. Caso o navegador bloqueie download por CORS, use o botão Baixar ZIP e selecione o arquivo local. O explorador usa a API nativa DecompressionStream (deflate-raw) e valida CRC32. A extração direta em pasta depende de showDirectoryPicker, que não é universal no Android. O modo com build.py não depende dessa API para listar/ler código. Não é necessário CDN ou npm.

## Atualização do APK
O ZIP atual é fonte Java/Android, não um APK ou versão WebGL. `manifest.json` é o primeiro passo para um atualizador Android: `latest` tem `version`, `url`, `sha256`, `size`, `apk` (null enquanto não houver pipeline de APK). Não use o ZIP como instalador. Uma etapa posterior deverá compilar e assinar um APK com a mesma chave da instalação e versionCode maior, publicar o APK e fornecer manifesto específico; a engine precisa consultar o manifesto e solicitar instalação via Android. Nunca hospede chaves privadas de produção no GitHub/Netlify. O ZIP V46 contém `prengine/assets/apk-tools/test.jks`; trate como chave de teste pública, não como segredo de produção. Não há publicação automática de APK neste kit.

## Limites
ZIP padrão (store/deflate); sem ZIP64 ou criptografia no navegador. Limites de 256 MB compactados no navegador, 512 MB descompactados, 96 MB por arquivo e 15.000 entradas. O build valida nomes e rejeita links simbólicos. A página mostra código como texto, não executa os arquivos. A extração no servidor publica o conteúdo do ZIP mais recente, portanto confira se não há credenciais antes do push. O site não edita o GitHub nem o projeto no celular.
