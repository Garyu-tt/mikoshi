[English](README.md) · [Русский](README.ru.md) · [**Українська**](README.uk.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/mikoshi-banner-dark.svg">
  <img alt="Mikoshi — середовище конектомів" src="docs/assets/brand/mikoshi-banner-light.svg" width="100%">
</picture>

[![Експеримент](https://img.shields.io/badge/stage-experimental-66519A?style=flat-square)](docs/public/STATUS.md)
[![GPL-3.0+](https://img.shields.io/badge/license-GPL--3.0%2B-485E76?style=flat-square)](LICENSE)

**Конектоми на CPU: явний стан, походження даних і контрольні точки.**

[Документація](docs/README.md) · [Статус](docs/public/STATUS.md) · [Плани](docs/public/ROADMAP.md) · [Релізи](https://github.com/Garyu-tt/mikoshi/releases)

## Навіщо я створюю Mikoshi

Я хочу вивчати нервову систему через її топологію, сигнали та стан.
Mikoshi поєднує виконувані кола, 2D-проєкції й Engram у рекурсивному
модулі AdamantiumToolKit / Mechanicus IDE.

Я — **Mirbi (Garyu-tt)**, засновник, автор концепції та архітектури.
Я визначаю вимоги й критерії перевірки; LLM і кілька незалежних
ШІ-агентів допомагають із кодом, дослідженнями, налагодженням і тестами.
Я вкладаю значні власні кошти, обчислювальні ресурси та час.
Основа довіри — відтворюваність і рев'ю; [авторство вказане явно](docs/public/CREDITS.md).

## Що реалізовано

| Напрям | Можливості |
| --- | --- |
| Модулі | Версії маніфестів, залежності, живі capabilities, перемикання. |
| Нейронне середовище | Обмежені CPU LIF-кола, нервова шина, опційні адаптери закріплених джерел сітківки. |
| Engram | Контракти збереження/відновлення, перевірка джерел і стану. |
| Інтерфейс | Вбудовувані 2D-проєкції сітківки, мозку й спинного мозку; локальний API з авторизацією. |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/mikoshi-architecture-dark.svg">
  <img alt="Mikoshi: архітектура" src="docs/assets/brand/mikoshi-architecture-light.svg" width="100%">
</picture>

## Результати та межі

**18 грудня 2026:** main [`53b362da`](docs/public/STATUS.md);
105 локальних тестів пройдено. У [звіті R13](docs/retina_r13.md):
920 × 920 на око, синтетичний вхід, 802 451 однаковий спайк та ідентичний
стан після продовження з Engram. Потрібні зовнішні джерела сітківки
з перевірюваними хешами.

Фізичні сенсори/приводи, повний мозок, ізоляція процесів та експлуатаційна
інтеграція хоста не підтверджені. Допуск capabilities діє всередині процесу.
[Докази та дослідження](docs/public/STATUS.md).

## Локальний запуск

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
python -m unittest discover -s tests -q
python tools/verify_size.py
python -m server.api
```

Відкрийте `http://127.0.0.1:8768` із тимчасовим токеном із консолі сервера.
Локальний Bearer token не замінює IAM/SSO хоста.
[Налаштування та джерела](docs/public/GETTING_STARTED.md).

## Екосистема й авторство

[Noosphere](https://github.com/Garyu-tt/noosphere-lite-mcp) досліджує постійну пам'ять
агентів. [HQ500M](https://github.com/Garyu-tt/mikoshi-hq500m) та
[HQ8.6B](https://github.com/Garyu-tt/mikoshi-hq8.6b) — окремі дослідження
синтетичних нейронних адрес, не виміряні біологічні конектоми.
[Попередній Children](https://github.com/Garyu-tt/mikoshi/tree/archive/legacy-children-2026-11-18)
збережено в архівній гілці.

[Авторство й подяки](docs/public/CREDITS.md) ·
[Сторонні матеріали](docs/public/THIRD_PARTY_NOTICES.md) · [AUTHORS](AUTHORS.md).
Оригінальна робота — GPL-3.0-or-later; попередні дозволи зберігаються.
