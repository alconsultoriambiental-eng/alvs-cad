# Licenças de terceiros

O ALVS CAD tem código fechado. Só entram no programa bibliotecas com licença permissiva
(MIT, BSD, Apache, ISC, MPL) ou LGPL ligada dinamicamente. Nada com licença GPL é incorporado.
Cada nova dependência é registrada aqui antes de entrar no código.

| Componente | Uso | Licença | Forma de uso | Desde |
| --- | --- | --- | --- | --- |
| Qt 6 (Qt Base / Widgets) | Interface do aplicativo | LGPL-3.0 | Ligação dinâmica; o instalador traz as bibliotecas do Qt separadas e o aviso de licença | 0.1 |
| SQLite 3.53.2 | GeoPackage (.gpkg) | Domínio público | Código-fonte embutido em `third_party/sqlite`, sem alterações | 0.1 |

O núcleo (`core/`) só usa o SQLite embutido (para o GeoPackage); o resto, geometria, UTM, leitura e
gravação de DXF e a linha de comando foram escritos no projeto. O DXF segue a especificação pública
da Autodesk (AutoCAD DXF Reference).

## Planejadas (ainda não incluídas)

| Componente | Uso | Licença |
| --- | --- | --- |
| GDAL | Raster e vetor GIS, mapa de fundo | MIT |
| PROJ | Sistemas de coordenadas | MIT |
| GEOS | Operações entre polígonos | LGPL-2.1 |
| ODA Drawings SDK | DWG | Comercial (assinatura ODA) |
| Open CASCADE (OCCT) | Sólidos 3D | LGPL-2.1 com exceção |
