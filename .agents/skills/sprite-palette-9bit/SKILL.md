---
name: sprite-palette-9bit
description: Convierte sprites/tiles a 9-bit RGB (16 colores por subpaleta) para rescomp de SGDK.
---

# Conversión 9-bit
1. Reserva índice `0` para transparencia.
2. Cuantiza canales RGB a pasos de 3 bits (`0, 36, 73, 109, 146, 182, 219, 255`).
3. Genera `res/sprites.res` y un informe de advertencias.
