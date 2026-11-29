# Proton Engine Online — sincronização GitHub / Netlify

Substitua `index.html` e `build.py` na raiz da branch `main` do repositório `wkaique266-hub/Protonengine`. O `netlify.toml` é o mesmo: `python3 build.py`, pasta publicada `dist`.

1. Mantenha `Proton_Preview41_V48_Online_Update.zip` na raiz e a Release `V48` publicada com `Proton_Preview41_V48_Online_Update.apk` (mesmo nome-base do ZIP). Para versões futuras, siga a mesma convenção.
2. Confirme as alterações no GitHub. No Netlify, confirme a ligação com esse repositório, branch de produção `main`, builds ativadas e publicação automática ativa. Em Deploys, execute um novo deploy de produção; se necessário, use a opção de limpar cache e repetir o deploy.
3. Confira `https://proton3d.netlify.app/manifest.json`: `latest.version` deve ser `Preview 41 V48`, e `latest.apk` deve conter `name`, `size`, `sha256` e `url` relativo a `packages/`. `build.commit` indica o commit usado na publicação, e `build.published_at` indica a hora da build.
4. Só então abra Atualizações na V47. Não desinstale a engine. O APK precisa ter mesmo pacote, mesma assinatura e versionCode superior.

O index consulta o GitHub e o manifesto em paralelo. Se o GitHub tiver uma versão mais recente, mostra essa versão no site, mas avisa que o atualizador Android ainda depende do manifesto Netlify. Se a API GitHub estiver disponível, o botão APK usa o asset da Release correspondente diretamente; não altera o atualizador instalado.

O build publica a nova versão do ZIP mesmo quando o espelhamento do APK falha. Nessa situação, `latest.apk` fica nulo e `apk_error` contém o diagnóstico; não confunda o ZIP publicado com uma atualização Android instalável. Confira o log do deploy e o nome exato do APK. O build mantém os caminhos e o schema 1 já aceitos pela V47/V48.

Se o site ainda exibir a interface antiga após o commit, confira se o novo deploy aparece como Published em produção (não apenas Ready/Preview). Se falhar, examine a primeira mensagem de erro do Deploy log. Não é necessário criar outro APK só para resolver o deploy do site.

Validação local: ZIPs V47 e V48 reais; consulta GitHub e espelhamento de APK simulados; manifesto novo mesmo com falha no espelhamento, manifesto com APK simulado e SHA-256, seleção da versão mais recente e comportamento quando a rede está indisponível. Não foi realizado deploy real, download do APK público nem teste de instalação Android neste ambiente.
