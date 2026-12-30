# Restricciones de Mega Drive (SGDK)
- RAM principal: 64 KB (evitar fragmentación; usar estructuras estáticas).
- VRAM: 64 KB; CRAM: 4 paletas x 16 colores (9-bit RGB).
- `SPR_update()` una vez por frame; evitar llamadas de DMA pesadas en mitad de una animación.
