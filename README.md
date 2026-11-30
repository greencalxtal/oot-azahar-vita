# Ocarina of Time 3D para PS Vita (sobre Azahar)

![LiveArea](src/citra_vita/sce_sys_oot3d/livearea/contents/bg.png)

Fork del [port de Azahar a PS Vita de Grarak](https://github.com/Grarak/azahar) con una
"edición OoT3D": un VPK propio que arranca directamente *The Legend of Zelda: Ocarina of Time
3D* desde **tu** `.cia`, sin lista de juegos, sin descifrar nada a mano y sin `aes_keys.txt`,
con la pantalla única ya configurada.

Este repositorio **no contiene el juego, ni claves, ni el mod**: necesitas tu propia copia de
OoT3D. Probado con la versión europea Rev 1 (`0004000000033600`). Las demás regiones arrancan
igual, pero el mod que pongas tiene que ser el de tu región.

## Qué hace

- **Arranque directo**: al abrir la burbuja *Ocarina of Time 3D* se carga el juego. Al salir
  del juego se cierra la app.
- **El `.cia` tal cual**: cifrado o descifrado, de la eShop o modificado por ti. La primera vez
  lo descifra con las claves que ya trae el emulador y lo deja en caché (unos minutos, con barra
  de progreso); las siguientes veces arranca al momento. Si cambias el CIA por otro, lo nota y
  lo prepara de nuevo. El CIA original nunca se modifica.
- **Pantalla única**: layout de una sola pantalla y stick derecho como C-stick la primera vez.
  La pantalla inferior no se dibuja mientras no se ve, lo que ahorra GPU.
- **Mod de pantalla única opcional**: [Ocarina ReFramed](https://github.com/OTPR26/OOT3DHud)
  (GPL-3.0) pasa a la pantalla de arriba los botones, el mapa y los objetos de la de abajo.

## Instalación

### 1. Lo que hace falta

- PS Vita en firmware **3.60, 3.65, 3.68 o 3.73** con HENkaku (como el Azahar original).
- VitaShell para instalar el VPK.
- Tu `.cia` de Ocarina of Time 3D y unos 500 MiB libres en `ux0:` para la copia descifrada.

### 2. Compilar el VPK

No hay VPK precompilado: se compila desde este repositorio. Hace falta
[VitaSDK](https://vitasdk.org), **clang 21** (no 22 ni posteriores), `lld`, `ninja` y `cmake`.
Los detalles del toolchain están en [docs/building.md](docs/building.md).

```bash
git clone --recursive https://github.com/greencalxtal/oot-azahar-vita.git
cd oot-azahar-vita
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_TOOLCHAIN_FILE=CMakeModules/toolchain-vita-clang.cmake
ninja -C build src/citra_vita/citra_vita_oot3d.vpk-vpk
```

El resultado es `build/src/citra_vita/citra_vita_oot3d.vpk` (título `AZOT00001`). Se instala al
lado del Azahar normal sin pisarlo, y los dos comparten partidas y ajustes en
`ux0:data/azahar/`.

Opcional: para que el VPK lleve el mod dentro, añádelo al zip del VPK bajo
`mods/0004000000033600/` (`code.ips`, `exheader.bin`, `romfs/`), con un fichero `mods/VERSION`
que diga su versión. Al arrancar, la app lo copia a su sitio y lo actualiza cuando cambia esa
versión.

### 3. Copiar los ficheros a la Vita

1. Instala `citra_vita_oot3d.vpk` con VitaShell.
2. Copia tu `.cia` a **`ux0:data/oot3d/`**. Si hay varios, se usa el modificado más
   recientemente.
3. Mod de pantalla única, si no lo lleva el VPK: baja de las
   [releases de Ocarina ReFramed](https://github.com/OTPR26/OOT3DHud/releases) el zip
   *Single-Screen Mods*, busca dentro la carpeta de tu región (`0004000000033600` en Europa) y
   cópiala a `ux0:data/azahar/load/mods/`, de modo que quede
   `ux0:data/azahar/load/mods/0004000000033600/code.ips`.
4. Pon la CPU a 500 MHz si usas un plugin de overclock (lo mismo que pide Azahar).

### 4. Jugar

Abre la burbuja *Ocarina of Time 3D*. La primera vez verás "descifrando… MiB" durante unos
minutos; luego empieza el juego. El botón PS abre el menú de Azahar (layout, controles,
guardado rápido, etc.).

## Ajustes opcionales

Crea `ux0:data/oot3d/env.txt` con líneas `CLAVE=VALOR` (`#` comenta). Sin el fichero se usan
los valores por defecto:

| Clave | Defecto | Qué hace |
|---|---|---|
| `OOT_HIDEBOTTOM` | `1` | `0` vuelve a dibujar la pantalla inferior oculta, por si falta algún efecto gráfico. |
| `OOT_MODS` | `1` | `0` quita el mod que copió el VPK y juegas sin él. Un mod que hayas puesto tú no se toca. |
| `OOT_DEFAULTS` | `1` | `0` no aplica los ajustes de pantalla única la primera vez. |
| `OOT_COMPRESS` | `0` | `1` guarda la caché comprimida: ocupa menos y lee más lento. |

## Rutas en la Vita

- `ux0:data/oot3d/`: tu `.cia`, `env.txt`, `aes_keys.txt` (opcional) y `cache/` (la copia
  descifrada; se puede borrar y se vuelve a generar).
- `ux0:data/azahar/`: partidas (`sdmc/`), ajustes, caché de shaders, mods (`load/mods/`) y el
  log (`log/azahar_log.txt`), compartidos con el Azahar normal.

## Problemas frecuentes

- **"No hay juego"**: no hay ningún `.cia` en `ux0:data/oot3d/` (cuidado con extensiones como
  `.cia.txt`).
- **Error al descifrar**: el CIA está incompleto o dañado. Las claves del emulador sirven para
  los CIA normales; si tu CIA necesita otras, pon tu `aes_keys.txt` en `ux0:data/oot3d/` y se
  usarán por encima de las internas.
- **Fallos gráficos**: prueba `OOT_HIDEBOTTOM=0` en `env.txt`.
- **Cuelgues**: abre un issue con el log (`ux0:data/azahar/log/azahar_log.txt`) y el
  `ux0:data/azahar/crashes/crash-….zip` que nombra el aviso de Azahar.

## Cambios respecto a Grarak/azahar

- `src/core/file_sys/cia_decrypt.*`: CIA cifrado → CXI descifrado, en streaming, comprobado con
  los hashes del NCCH.
- `src/core/hw/aes/key.*`: `LoadBuiltInKeys()` y `LoadUserKeys()`.
- `src/citra_vita/oot3d_edition.*`: arranque directo, caché, mod y ajustes de la primera vez;
  target `citra_vita_oot3d.vpk-vpk`.
- `src/citra_vita/sce_sys_oot3d/`: burbuja y LiveArea, generados por
  `src/citra_vita/tools/oot3d_livearea.sh` a partir de las imágenes de `sce_sys_oot3d/src/`
  (para usar otras, cámbialas por las tuyas con los mismos nombres y vuelve a ejecutarlo).
- `src/video_core/renderer_sgxd/render_thread.*`: no dibujar la pantalla inferior oculta.
- `src/vita_compat/` y otros ajustes para compilar con VitaSDK más viejos o más nuevos.

Para lo demás (ejecución nativa, sgxd, depuración) sirve la documentación del port original:
[ejecución nativa](docs/native-execution.md), [hilos](docs/threads.md),
[sgxd](docs/sgxd/README.md) y [depuración](docs/debugging.md).

## Créditos

- El equipo de Azahar y Grarak, por el port a PS Vita.
- OTPR26, por Ocarina ReFramed (no incluido).
- vitaGL, Vita3K y VitaSDK.
- @TheIronUniverse, por el LiveArea del Azahar original.
- Las imágenes de la burbuja y el LiveArea son arte promocional de Nintendo (*The Legend of
  Zelda* es marca de Nintendo); proyecto de fans, sin ánimo de lucro ni relación con Nintendo.

Licencia: GPL-2.0 o posterior, como Azahar ([license.txt](license.txt)).
