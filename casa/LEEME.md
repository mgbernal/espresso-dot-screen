# Café en Home Assistant

Qué hace: guarda todos los tiros para siempre, los enseña en un panel y avisa de batería, lavado, café pasado de fecha y
café en su punto. Deja también un resumen por café y, si quieres, añade cada tiro a una hoja de Google.
La placa no lo necesita: con Home Assistant apagado se hace café igual.

## Instalar

Haz antes una copia de seguridad de Home Assistant.

1. **Router:** reserva una IP fija para la placa (en los ficheros de ejemplo es `192.168.1.50`) y cámbiala en `espresso.yaml`
   (`shell_command`) y en `panel.yaml` (botón «Abrir cafés y tiros»).
2. **Placa:** Ajustes → Dispositivos y servicios. Si sale «Timemore PoC» como descubierto, añádelo; si no, «Añadir
   integración» → ESPHome y escribe la IP. No pide contraseña.
   Si ya estaba añadida, abre la entidad «Peso» y desactívala: en directo llena la base de datos.
3. **Ficheros:** con Samba o el editor de ficheros de Home Assistant:

   | De aquí | A Home Assistant |
   |---|---|
   | `copia_tiros.py` | `/config/cafe/copia_tiros.py` |
   | `espresso.yaml` | `/config/packages/espresso.yaml` |

4. **`configuration.yaml`:** si no tienes ya una carpeta de paquetes, añade la línea `packages` **dentro** del bloque
   `homeassistant:` que tengas. Si no existe ese bloque, añade las dos:

   ```yaml
   homeassistant:
     packages: !include_dir_named packages
   ```

5. **Comprobar y reiniciar:** Herramientas para desarrolladores → YAML → «Comprobar configuración». Reinicia solo si no
   da errores.
6. **Panel:** en un panel tuyo, Editar → vista nueva → menú → «Editar en YAML» y pega `panel.yaml`.
7. **Móvil:** en `espresso.yaml`, en `cafe_avisa`, escribe el servicio de tu móvil entre las comillas de `movil`, por
   ejemplo `notify.mobile_app_iphone`. Vacío, los avisos salen solo dentro de Home Assistant.

8. **Hoja de Google (opcional):**
   1. Crea una hoja de cálculo en Google Drive con una pestaña llamada `Tiros`.
   2. Abre `/config/cafe/historial.csv` e importa su contenido en esa pestaña (Archivo → Importar), una sola vez.
   3. En Home Assistant, Ajustes → Dispositivos y servicios → «Añadir integración» → Google Sheets, y conéctala con tu
      cuenta de Google.
   4. Abre la integración, pulsa los tres puntos de la hoja y copia su identificador (o búscalo en Herramientas para
      desarrolladores → Acciones → «Google Sheets: Append to sheet», campo de la hoja).
   5. En `espresso.yaml`, en `cafe_copia`, pégalo entre las comillas de `hoja` y reinicia.

   Desde ahí, cada tiro nuevo se añade solo, con las columnas de la placa. Si cambias el sabor o la nota de un tiro ya
   copiado, el cambio llega a `historial.csv` pero no a la hoja.

## Comprobar

- Pulsa «Copiar el historial ahora» en el panel. Debe cambiar la hora de la última copia y aparecer
  `/config/cafe/historial.csv`, que se abre con Excel.
- Junto al historial aparece `/config/cafe/resumen.csv`: una fila por café con sus tiros, el tiempo medio, cuántos
  salieron en su tiempo y ricos, y su mejor tiro.
- Si el panel dice que no existe alguna entidad, Home Assistant le puso otro nombre. Búscalo en Herramientas para
  desarrolladores → Estados y cámbialo en `espresso.yaml` y `panel.yaml`.

## Cosas que conviene saber

- Hasta la primera copia, «Última copia» enseña la medianoche de hoy: es como la muestra Home Assistant sin dato.
- El historial nunca borra: un tiro eliminado en la placa se queda, con «En la placa» vacío.
- No edites `historial.csv` directamente: la copia siguiente rechaza un fichero que no entiende. Trabaja con un duplicado.
- No lo pongas en `/config/www`: esa carpeta se ve sin contraseña.
- Si la placa está apagada no hay aviso; la copia siguiente lo recoge todo.

## Quitar

Borra `/config/packages/espresso.yaml` y la vista, y reinicia. El historial sigue en `/config/cafe/historial.csv`.
