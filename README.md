<div align="center">
  <img src="res/BattSkyra-logo.png" width="94" alt="Логотип BattSkyra">
  <h1>BattSkyra</h1>
  <p><strong>Заряд устройств и погода рядом с часами Windows</strong></p>
  <p>Windows 10/11 x64 &nbsp; · &nbsp; C++17 / Win32 &nbsp; · &nbsp; GPL-3.0-or-later</p>
  <p><a href="https://github.com/Alexandr-Evil/BattSkyra/releases/latest"><strong>Скачать последнюю версию</strong></a> &nbsp; · &nbsp; <a href="docs/SUPPORTED-DEVICES.md">Устройства</a> &nbsp; · &nbsp; <a href="CHANGELOG.md">Что нового</a> &nbsp; · &nbsp; <a href="docs/README.en.md">English</a></p>
  <p><a href="https://github.com/Alexandr-Evil/BattSkyra/issues/new?template=bug.md">Сообщить об ошибке</a> · <a href="https://github.com/Alexandr-Evil/BattSkyra/issues/new?template=device.md">Добавить устройство</a> · <a href="https://github.com/Alexandr-Evil/BattSkyra/issues/new?template=feature.md">Предложить идею</a> · <a href="https://github.com/Alexandr-Evil/BattSkyra/actions/workflows/build.yml">Сборки</a></p>
</div>

Наведите курсор на виджет, чтобы увидеть, сколько заряда осталось у мыши, понадобится ли зонт и как изменится температура за ближайшие шесть часов. Для погоды через Open-Meteo регистрация и API-ключ не нужны.

<p align="center">
  <img src="docs/card-dark144.png" width="43%" alt="Тёмная карточка с погодой и зарядом мыши">
  <img src="docs/card-light144.png" width="43%" alt="Светлая карточка">
</p>

<p align="center"><sub>Примеры с тестовыми данными, отрисованные самим приложением. На панели задач значки остаются монохромными.</sub></p>

<a id="download"></a>
## Скачать и запустить

Откройте [Releases](https://github.com/Alexandr-Evil/BattSkyra/releases) на странице репозитория, выберите последнюю версию и раскройте **Assets**. Нужен один из двух файлов:

| Файл | Как запустить |
| --- | --- |
| **[BattSkyra-Setup-0.3.0.exe](https://github.com/Alexandr-Evil/BattSkyra/releases/download/v0.3.0/BattSkyra-Setup-0.3.0.exe)** | Установить и открыть из меню «Пуск». |
| **[BattSkyra-0.3.0-windows-x64.zip](https://github.com/Alexandr-Evil/BattSkyra/releases/download/v0.3.0/BattSkyra-0.3.0-windows-x64.zip)** | Распаковать в отдельную папку и запустить **BattSkyra.exe**. |

**Code → Download ZIP** скачивает исходники, не готовую программу. Обе сборки используют настройки профиля Windows. Перед обновлением завершите предыдущую версию через **Выйти**. Для сверки файлов откройте PowerShell в папке загрузки, выполните `Get-FileHash .\BattSkyra-Setup-0.3.0.exe` и сравните результат с **SHA256SUMS.txt** из того же релиза.

> При первом запуске проверьте город и раздел **Экран блокировки**. Виджет на экране блокировки по умолчанию включён и может обновить фон. Если он не нужен, отключите его в настройках.

## Первые настройки

1. Нажмите на виджет возле часов и откройте **Настройки → Виджеты**. Выберите батареи, погоду или оба варианта. Предпросмотр реагирует на изменения.
2. В разделе **Город и сервисы** введите город, нажмите **Найти**, проверьте регион и нажмите **Применить**. Для поиска на русском российские города показываются первыми среди полученных результатов.
3. Оставьте **Open-Meteo** для почасового прогноза и предупреждений об осадках. Для текущей погоды можно отдельно включить WeatherAPI.com или AccuWeather, ввести свой ключ и выбрать источник.
4. Наведите курсор на панель задач. В карточке появятся погода, прогноз и индикаторы заряда. Если виджет недоступен, проверьте область уведомлений.

## Что можно настроить

- **Заряд.** Мыши, клавиатуры, гарнитуры и геймпады по Bluetooth или через поддерживаемые USB-приёмники. Порог уведомления — 5–30% либо «Выключено».
- **Погода.** Температура, ощущаемая температура, ветер в м/с, влажность и давление в мм рт. ст. Интервал обновления — 5, 15, 30 или 60 минут.
- **Осадки.** При прогнозе начала осадков в ближайший час Open-Meteo позволяет показать предупреждение с примерным временем. Это прогноз с шагом 15 минут, не экстренное оповещение.
- **Оформление.** Светлая и тёмная темы, цвет виджета, плавное появление карточки, Acrylic на совместимых системах и непрозрачный фон на остальных.
- **Обновления.** Необязательная проверка GitHub Releases: в разделе «О программе» укажите **Alexandr-Evil/BattSkyra**. Пустое поле отключает проверку. Установка только вручную.

## Если что-то не работает

| Симптом | Что проверить |
| --- | --- |
| Вместо процента — прочерк | Не все устройства передают процент на каждом интерфейсе. Сверьте модель, приёмник и тип подключения с [каталогом драйверов](docs/SUPPORTED-DEVICES.md). |
| Нет прогноза | Включите погоду, проверьте город, сеть и выбранный источник. Почасовая шкала доступна для свежих данных Open-Meteo. |
| Нет предупреждений | Проверьте уведомления Windows, режим «Не беспокоить» и переключатели BattSkyra. |

Каталог унаследован от Wedgu: отметка о тестировании не означает, что каждое устройство проверено в BattSkyra. Внешняя утилита HeadsetControl в релиз не входит. Часть новых подписей пока доступна только на русском.

[Сборка и тесты](CONTRIBUTING.md) · [Данные и сеть](docs/PRIVACY.md) · [Безопасность](SECURITY.md)

## Происхождение и лицензия

BattSkyra — самостоятельная модификация [Wedgu](https://github.com/unioneon/Wedgu), основанного на [Wireless Device Battery Monitor](https://github.com/krisgfx9/Wireless-Device-Battery-Monitor). Лицензия — [GNU GPL v3 или позднее](LICENSE). Сохранены [история изменений](LOCAL-CHANGES.md), [благодарности](UPSTREAM-README.md) и [сторонние уведомления](installer/THIRD_PARTY_NOTICES.txt).

Погодные данные: [Open-Meteo](https://open-meteo.com/) · географические данные: [GeoNames](https://www.geonames.org/) · [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Значения округляются, давление переводится в мм рт. ст. Применяются [условия API](https://open-meteo.com/en/terms). Дополнительные источники: [WeatherAPI.com](https://www.weatherapi.com/) и [AccuWeather](https://www.accuweather.com/).
