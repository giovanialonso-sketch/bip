# Firmware do Bip

Programa que roda na placa do robô. É o [Xiaozhi](https://github.com/78/xiaozhi-esp32) v2.6.0 (licença MIT, em `LICENSE-xiaozhi`) mais uma placa própria, a `bip`.

**Para gravar, use a página [Gravar o Bip na placa](https://giovanialonso-sketch.github.io/bip/gravar/)**, no Chrome ou Edge de um computador. Ela também traz as ligações e a configuração.

## Peças

ESP32-S3 N16R8, microfone INMP441, amplificador MAX98357A e OLED SSD1306 128x64. Os pinos estão em `placa-bip/config.h` e são os mesmos da placa `bread-compact-wifi` do Xiaozhi.

## O que a placa `bip` acrescenta

- `bip_face`: o rosto do app, com as mesmas expressões, desenhado para a tela preto e branco.
- `bip_display`: mostra o rosto, e troca para texto só nos avisos (Wi-Fi, código de ativação, erros).
- `bip_timers`: timers, lembretes e sessões de foco por voz. Tocam sem internet, mas se perdem se a placa desligar.

## E o Troko?

O Troko usa o mesmo Xiaozhi, na placa `wk-esp32s3-dev`, que já vem no projeto. As funções próprias dele (hábitos, Telegram, animações) não têm código publicado no site. O arquivo pronto que o site oferece é para outra tela (ST7789) e outros pinos, então não serve para estas peças.

## Compilar

O GitHub compila a cada mudança nesta pasta (`.github/workflows/firmware.yml`). Fora do ramo `main`, ele também guarda o resultado em `gravar/firmware/`, que é o que a página grava. A versão nova vai ao ar quando o pull request é aceito.

Para compilar no computador, com o ESP-IDF 6.1:

```sh
git clone --depth 1 --branch v2.6.0 https://github.com/78/xiaozhi-esp32
python3 firmware/instalar_placa.py xiaozhi-esp32
cd xiaozhi-esp32
python scripts/build.py bip --name bip --language pt-BR --wake-word wn9_jarvis_tts
```
