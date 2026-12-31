[English](README.md) | **Español**

# Soporte de sobremesa para la LCDWIKI E32R40T

En vertical, reclinado 12° y con el USB-C abajo. El cable sale por una ranura abierta detrás, así que no hay
que enhebrarlo.

![Despiece](../docs/stand-exploded.jpg)

> Las holguras se han comprobado por ordenador contra el modelo 3D del fabricante. **Todavía no se ha
> impreso**: imprime primero la trasera y el marco y comprueba el encaje.

| Archivo | Pieza | Medidas (mm) | Relleno |
|---|---|---|---|
| `soporte-trasera.stl` | Bandeja trasera | 66,5 × 116,7 × 11,3 | 15 % |
| `soporte-marco.stl` | Marco frontal | 66,5 × 116,7 × 6 | 15 % |
| `soporte-peana.stl` | Peana | 74 × 119 × 71,5 | 25 % |

`e32r40t_soporte.scad` es el modelo paramétrico: `openscad -D 'pieza="peana"' -o soporte-peana.stl e32r40t_soporte.scad`

## Impresión
PLA o PETG, capa de 0,2 mm, 3 perímetros y sin soportes. Los archivos ya vienen orientados.

## Montaje
1. Pon la placa en la bandeja, con el USB-C en su muesca.
2. Coloca el marco y sujétalo con **cuatro tornillos M3×10** desde atrás (mejor de cabeza avellanada). Roscan
   en el plástico: no aprietes de más.
3. Enchufa el cable, baja la caja en la peana y deja el cable en la ranura trasera.
4. Gira la imagen para que el USB quede abajo: `firmware/tools/girar.py <ip-del-panel> abajo`.

## Lastre (recomendado)
Los seis huecos de 24,4 × 9 mm bajo la peana admiten tres monedas de 1 € o cuatro arandelas anchas de M8 cada
uno. Según los cálculos, un empujón en lo alto de la pantalla la vuelca con unos 160 g sin lastre y 230 g con
él. Tápalos con cinta. También hay cuatro rebajes para pies de goma de 10 mm.
