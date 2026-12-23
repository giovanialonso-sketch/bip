# Firmware da Sexta-feira

Programa que roda na placa do robô. É o [Xiaozhi](https://github.com/78/xiaozhi-esp32) v2.6.0 (licença MIT, em `LICENSE-xiaozhi`) mais uma placa própria, a `sexta-feira`.

**Para gravar, use a página [Gravar a Sexta-feira na placa](https://giovanialonso-sketch.github.io/bip/gravar/)**, no Chrome ou Edge de um computador. Ela também traz as ligações e a configuração.

## Peças

ESP32-S3 N16R8, microfone INMP441, amplificador MAX98357A e OLED 128x64 I2C de 4 pinos: a de 2,42" (SSD1309), que é a da case, ou a de 0,96" (SSD1306). A de 2,42" ainda não foi testada. Os pinos estão em `placa/config.h` e são os mesmos da placa `bread-compact-wifi` do Xiaozhi.

## O que muda em relação ao Xiaozhi

Placa própria, em `placa/`:

- `sound_bars`: o visor, com barras de som que nascem no centro. Elas seguem o volume real: o da voz da Sexta-feira quando ela fala e o do microfone quando ela ouve. Para trocar por uma onda, mude `DISPLAY_STYLE` em `config.h` para `kWave`.
- `sexta_display`: mostra as barras na tela inteira, o que esconde o relógio e o ícone do Wi-Fi. Elas encolhem quando chega um aviso curto, como o de um timer, e dão lugar ao texto nos avisos maiores (Wi-Fi, código de ativação, erros).
- `sexta_timers`: timers, lembretes e sessões de foco por voz. Tocam sem internet, mas se perdem se a placa desligar.

No próprio Xiaozhi, em `xiaozhi.patch`:

- Duas palavras de ativação ao mesmo tempo. "Jarvis" usa um modelo pronto (WakeNet). "Sexta-feira" não tem modelo pronto: quem a reconhece é o MultiNet 7, um modelo de inglês, a partir dos sons escritos em `placa/palavras.json`.
  - No simulador, com quatro vozes brasileiras sintéticas, em duas rodadas: "Sexta-feira" acordou em 83 de 96 tentativas, e 7 de 136 outras frases acordaram sem querer, quase todas com "feira", "fera" ou "sexta". A lista de sons foi ajustada com essas mesmas vozes, então numa casa de verdade pode ser pior.
  - Falar o dia da semana também acorda.
  - O teste fica em `testes/palavra/` e roda no GitHub quando `palavras.json` muda (`.github/workflows/palavra.yml`).
- Enquanto a Sexta-feira fala, só "Jarvis" a interrompe. A placa não cancela o próprio eco, então ela acordaria ao dizer "sexta-feira" numa resposta.
- A rede de configuração do Wi-Fi se chama `Sexta-feira-XXXX`.

## E o Troko?

O Troko usa o mesmo Xiaozhi, na placa `wk-esp32s3-dev`, que já vem no projeto. As funções próprias dele (hábitos, Telegram, animações) não têm código publicado no site. O arquivo pronto que o site oferece é para outra tela (ST7789) e outros pinos, então não serve para estas peças.

## Compilar

O GitHub compila a cada mudança nesta pasta (`.github/workflows/firmware.yml`). Fora do ramo `main`, ele também guarda o resultado em `gravar/firmware/`, que é o que a página grava. A versão nova vai ao ar quando o pull request é aceito.

Para compilar no computador, com o ESP-IDF 6.1:

```sh
git clone --depth 1 --branch v2.6.0 https://github.com/78/xiaozhi-esp32
python3 firmware/instalar_placa.py xiaozhi-esp32
cd xiaozhi-esp32
python scripts/build.py sexta-feira --name sexta-feira --language pt-BR --wake-word wn9_jarvis_tts
```
