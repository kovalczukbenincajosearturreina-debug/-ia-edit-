# AI Decorator (Geode mod para Geometry Dash)

## Como funciona
1. No editor aparece um botao **IA** em um canto da tela (o canto muda nas configuracoes do mod).
2. Toque nele, escreva como quer a decoracao (ex: "tema neon roxo, estrelas no fundo, correntes no teto") e toque em **Decorar!**.
3. O mod envia a IA um resumo do level (limites, blocos e espinhos) e o seu pedido.
4. A IA devolve uma lista de objetos de decoracao e o mod os cria no editor, ja selecionados, com suporte a desfazer.

Se voce selecionar objetos antes, so a area da selecao e decorada.

## Configuracao
Nas configuracoes do mod coloque sua **chave da API da Anthropic**
(https://console.anthropic.com). O uso e cobrado na sua conta.

- **Dicas de IDs**: a IA nao ve as imagens dos objetos. Ensine a ela: "IDs 1583-1590 sao pixel art; 503 e corrente".
- **Escanear IDs ate**: o mod testa os IDs ate esse numero e so permite os que o jogo marca como decoracao.

## Compilar
Requisitos: Geode CLI + SDK (https://docs.geode-sdk.org/getting-started/).

```
geode sdk install        # uma vez
cd ai-decorator
geode build
```

O arquivo `.geode` gerado em `build/` vai para a pasta `geode/mods` do jogo.

Sem toolchain local? Suba o projeto no GitHub: a Action em `.github/workflows/build.yml` compila para Windows, macOS e Android.

## Antes de publicar
Troque `seunome.ai-decorator` (id) e `Seu Nome` (developer) em `mod.json`.
