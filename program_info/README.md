# ChromaLarp program_info

Содержимое `program_info` описывает метаданные, иконки, desktop-файлы и шаблоны установщика ChromaLarp.

- `org.chromalarp.ChromaLarp.*` — иконки, desktop-файл, AppStream-метаданные и MIME-схема ChromaLarp.
- `chromalarp.rc.in`, `chromalarp.manifest.in` — ресурсы Windows.
- `chromalarp-installer/` — исходник NSIS-установщика, генератор страниц и скрипт сборки.
- `PrismLauncher.icon/`, `org.prismlauncher.*.svg` — оригинальные ассеты upstream Prism Launcher (CC BY-SA 4.0), сохранены для атрибуции/совместимости.

Часть имён целей CMake (`Launcher_CommonName = "PrismLauncher"`) оставлена для совместимости со скриптами сборки upstream; отображаемое имя приложения — ChromaLarp.
