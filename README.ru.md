# Nemo 3D Preview

![Пример PNG, созданного обработчиком](example.png)

Локальный XDG Thumbnailer для Nemo. Версия 0.1 создаёт только миниатюры.
Поддерживаются ASCII и бинарный STL, Wavefront OBJ и 3MF с треугольными
сетками, сборками, преобразованиями и ссылками на другие .model внутри ZIP.
Для OBJ используется веерная триангуляция, поэтому вогнутые многоугольники
могут отображаться неточно. Материалы, текстуры, расширения слайсеров и
настройки печати не учитываются. Внешние ресурсы не загружаются.
Для 3MF сначала читается встроенная PNG-миниатюра (до 16 МиБ и 4096×4096),
включая варианты Bambu Studio и OrcaSlicer. Она может показывать обложку
проекта или первый стол. Если подходящей картинки нет, рендерится геометрия.

## Debian 13 (amd64)

Скачайте .deb из [Releases](https://github.com/GeoLMg/nemo-3d-preview/releases/latest) и выполните `sudo apt install ./nemo-3d-preview_0.1.2_amd64.deb`. Для удаления используйте `sudo apt purge nemo-3d-preview`.

## Arch Linux

Из каталога исходников с установленной группой base-devel:

```sh
makepkg -si
```

Если пакет уже собран, вместо сборки:

```sh
sudo pacman -U ./nemo-3d-preview-0.1.2-1-x86_64.pkg.tar.zst
```

Для сборки нужны C++17, make, pkgconf и glm, для тестов Python 3.
Зависимости выполнения — glibc, gcc-libs, libarchive, libxml2 >= 2.13,
libpng и shared-mime-info. Сборка с установленными зависимостями и
генерация работают офлайн. Для использования в Nemo нужен сам Nemo.
Просмотр по пробелу и nemo-preview не затрагиваются.

Пакет устанавливает /usr/bin/nemo-3d-thumbnailer и
/usr/share/thumbnailers/nemo-3d.thumbnailer. Системная установка нужна,
чтобы обработчик был доступен внутри bubblewrap. Откройте локальный каталог
с моделями в режиме значков. Если Nemo уже запущен, дождитесь окончания
файловых операций, выполните `nemo -q` и снова откройте Nemo.

В настройках Nemo включите миниатюры локальных файлов и проверьте предел
размера. Посмотреть текущие значения и при необходимости установить 100 МиБ
для **всех** миниатюр Nemo можно так:

```sh
gsettings get org.nemo.preferences show-image-thumbnails
gsettings get org.nemo.preferences thumbnail-limit
gsettings set org.nemo.preferences thumbnail-limit 104857600
```

Для возврата к 1 МиБ используйте `gsettings set org.nemo.preferences thumbnail-limit 1048576`.
При ранее закэшированной ошибке проверьте копию модели под новым именем.
Для диагностики типа файла и генерации PNG вручную:

```sh
gio info -a standard::content-type ./part.obj
nemo-3d-thumbnailer 256 ./part.obj ./part.png
```

Ожидаются model/obj, model/stl или model/3mf. Расширение .obj также
встречается у других форматов. Обработчик не регистрирует общие типы
text/plain и application/octet-stream.

## Как это работает

Nemo через Cinnamon Desktop запускает отдельный процесс с аргументами
%s %i %o (размер, локальный путь, выходной PNG). Обработчик центрирует
проекцию, рисует грани на CPU с буфером глубины и сглаживанием, затем
завершается. Нет зависимости от дисплея, Wayland, X11, GPU или демона.
Стандартным кэшем XDG и проверкой времени изменения управляет файловый менеджер.

Ограничения на один запуск — 256 МиБ входных данных, 128 МиБ распакованных
частей модели 3MF, 1,5 млн треугольников, 768 МиБ адресного пространства,
12 секунд CPU, 20 секунд общего времени, PNG от 1 до 1024 пикселей.
Сложный XML или большое число перекрывающихся граней могут исчерпать
лимит раньше. При ошибке процесс возвращает ненулевой код.
Это генератор изображений, он не проверяет пригодность сетки для печати.

## Проверка и удаление

`make check` запускает тесты без установки. После установки для проверки
через Cinnamon Desktop нужны cinnamon-desktop и python-gobject:

```sh
XDG_CACHE_HOME="$(mktemp -d)" python3 test_nemo.py
sudo pacman -R nemo-3d-preview
```

Удаление снимает регистрацию и удаляет исполняемый файл. Общий кэш
миниатюр остаётся под управлением Nemo. Если использовался ручной
`sudo make install`, удаляйте через `sudo make uninstall`.

## English

Offline XDG thumbnailer for Nemo on Linux. Generates transparent PNGs from
binary/ASCII STL, OBJ and 3MF meshes with a CPU rasterizer. No preview window
or background service. On Arch install base-devel and run `makepkg -si`,
then reopen Nemo and enable local thumbnails. Increase the file size limit
in Nemo preferences for larger models. Run `make check` for offline tests.
Remove with `sudo pacman -R nemo-3d-preview`.

GPL-3.0-only. See [LICENSE](LICENSE).
