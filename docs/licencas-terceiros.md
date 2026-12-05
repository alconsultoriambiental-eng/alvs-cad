# Licenças de terceiros

O ALVS CAD tem código fechado. Só entram no programa bibliotecas com licença permissiva
(MIT, BSD, Apache, ISC, MPL, Boost) ou LGPL ligada dinamicamente. Nada com licença GPL é incorporado.
Cada nova dependência é registrada aqui antes de entrar no código.

| Componente | Uso | Licença | Forma de uso | Desde |
| --- | --- | --- | --- | --- |
| Qt 6 (Qt Base / Widgets) | Interface do aplicativo | LGPL-3.0 | Ligação dinâmica; o instalador traz as bibliotecas do Qt separadas e o aviso de licença | 0.1 |
| SQLite 3.53.2 | GeoPackage (.gpkg) | Domínio público | Código-fonte embutido em `third_party/sqlite`, sem alterações | 0.1 |
| Clipper 6.4.2 (Angus Johnson) | Interseção, união e diferença de polígonos; faixa fechada (buffer) | Boost Software License 1.0 | Código-fonte embutido em `third_party/clipper`, sem alterações; licença em `third_party/clipper/LICENSE_1_0.txt` | 0.1 |
| Delaunator (algoritmo) | Triangulação de Delaunay do TIN (`core/src/tin.cpp`) | ISC | Algoritmo reescrito em C++ a partir do Delaunator; aviso abaixo | 0.1 |

O núcleo (`core/`) só usa o SQLite embutido (para o GeoPackage), o Clipper embutido (operações entre polígonos) e o algoritmo do Delaunator (no TIN); o resto, geometria, UTM, leitura e
gravação de DXF e a linha de comando foram escritos no projeto. O DXF segue a especificação pública
da Autodesk (AutoCAD DXF Reference).

## Aviso do Delaunator (ISC)

```
ISC License

Copyright (c) 2021, Mapbox

Permission to use, copy, modify, and/or distribute this software for any purpose
with or without fee is hereby granted, provided that the above copyright notice
and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH
REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND
FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT,
INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS
OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER
TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF
THIS SOFTWARE.
```

## Planejadas (ainda não incluídas)

| Componente | Uso | Licença |
| --- | --- | --- |
| GDAL | Raster e vetor GIS, mapa de fundo | MIT |
| PROJ | Sistemas de coordenadas | MIT |
| GEOS | Operações topológicas avançadas (se o Clipper não bastar) | LGPL-2.1 |
| ODA Drawings SDK | DWG | Comercial (assinatura ODA) |
| Open CASCADE (OCCT) | Sólidos 3D | LGPL-2.1 com exceção |
