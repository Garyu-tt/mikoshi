[English](README.md) · [**Русский**](README.ru.md) · [Українська](README.uk.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/mikoshi-banner-dark.svg">
  <img alt="Mikoshi — среда коннектомов" src="docs/assets/brand/mikoshi-banner-light.svg" width="100%">
</picture>

[![Эксперимент](https://img.shields.io/badge/stage-experimental-66519A?style=flat-square)](docs/public/STATUS.md)
[![GPL-3.0+](https://img.shields.io/badge/license-GPL--3.0%2B-485E76?style=flat-square)](LICENSE)

**Коннектомы на CPU: состояние, происхождение данных, контрольные точки.**

[Документация](docs/README.md) · [Статус](docs/public/STATUS.md) · [Планы](docs/public/ROADMAP.md) · [Релизы](https://github.com/Garyu-tt/mikoshi/releases)

## Зачем я создаю Mikoshi

Я изучаю нервную систему через топологию, сигналы и состояние.
Mikoshi — рекурсивный модуль AdamantiumToolKit / Mechanicus IDE
с исполняемыми цепями, 2D-проекциями и Engram.

Я — **Mirbi (Garyu-tt)**, основатель, автор концепции и архитектуры.
Я задаю требования; LLM и несколько независимых ИИ-агентов помогают
с кодом, исследованиями, отладкой и тестами. Я вкладываю значительные
личные средства, вычисления и время. Критерии — воспроизводимость и ревью; [авторство указано явно](docs/public/CREDITS.md).

## Что реализовано

| Область | Возможности |
| --- | --- |
| Модули | Версии манифестов, зависимости, живые capabilities, переключения. |
| Нейронная среда | Ограниченные CPU LIF-цепи, нервная шина, опциональные адаптеры закреплённых исходников сетчатки. |
| Engram | Контракты сохранения/восстановления, проверка источников и состояния. |
| Интерфейс | Встраиваемые 2D-проекции сетчатки, мозга и спинного мозга; локальный API с авторизацией. |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/mikoshi-architecture-dark.svg">
  <img alt="Mikoshi: архитектура" src="docs/assets/brand/mikoshi-architecture-light.svg" width="100%">
</picture>

## Результаты и границы

**18 декабря 2026:** main [`53b362da`](docs/public/STATUS.md);
105 локальных тестов пройдено. В [отчёте R13](docs/retina_r13.md):
920 × 920 на глаз, синтетический вход, 802 451 совпавший спайк и идентичное
состояние после продолжения из Engram. Нужны внешние исходники сетчатки
с проверяемыми хешами.

Физические сенсоры/приводы, полный мозг, изоляция процессов и эксплуатационная
интеграция хоста не подтверждены. Допуск capabilities действует внутри процесса.
[Доказательства и исследования](docs/public/STATUS.md).

## Локальный запуск

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
python -m unittest discover -s tests -q
python tools/verify_size.py
python -m server.api
```

Откройте `http://127.0.0.1:8768` с временным токеном из консоли сервера.
Локальный Bearer token не заменяет IAM/SSO хоста.
[Настройка и исходники](docs/public/GETTING_STARTED.md).

## Экосистема и авторство

[Noosphere](https://github.com/Garyu-tt/noosphere-lite-mcp) исследует постоянную память
агентов. [HQ500M](https://github.com/Garyu-tt/mikoshi-hq500m) и
[HQ8.6B](https://github.com/Garyu-tt/mikoshi-hq8.6b) — отдельные исследования
синтетических нейронных адресов, не измеренные биологические коннектомы.
[Children](https://github.com/Garyu-tt/mikoshi/tree/archive/legacy-children-2026-11-18)
архивирован.

[Авторство и благодарности](docs/public/CREDITS.md) ·
[Сторонние материалы](docs/public/THIRD_PARTY_NOTICES.md) · [AUTHORS](AUTHORS.md).
Код — GPL-3.0-or-later; прежние разрешения сохраняются.
