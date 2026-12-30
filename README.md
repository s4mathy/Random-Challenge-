# Random Challenge

Mod de Geode para Geometry Dash 2.2091 (Windows y Android). *One game. Endless challenges.*

## Instalar
1. Instala Geode 6.2.0 o superior.
2. Descarga el archivo `.geode` de la seccion **Releases**.
3. Copialo a la carpeta `geode/mods` y reinicia el juego.
4. En el menu principal toca el boton **RC**.

## Agregar retos sin actualizar el mod
Edita `online/challenges.json`. El mod lo descarga solo.

- `challenges`: la lista del boton Online.
- `daily`: reto fijo para una fecha (`AAAA-MM-DD`). Sin fecha, se genera solo.

- `pool`: niveles online que usan los botones de dificultad (`easy`, `normal`, `hard`, `extreme`, `chaos`).

Campos: `level` (1-22) o `id` + `levelName` (nivel online), `target` (%), `attempts`, `time` (segundos), `nopause`, `diff` (0-4).
