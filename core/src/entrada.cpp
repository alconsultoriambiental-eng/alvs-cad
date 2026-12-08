#include "alvs/comandos/entrada.hpp"

#include <cctype>
#include <cmath>
#include <limits>
#include <regex>

#include "alvs/texto/texto.hpp"

namespace alvs::cmd {
namespace {

constexpr double NaN = std::numeric_limits<double>::quiet_NaN();

void trocarTodos(std::string& s, std::string_view de, std::string_view para) {
  if (de.empty()) return;
  size_t pos = 0;
  while ((pos = s.find(de, pos)) != std::string::npos) {
    s.replace(pos, de.size(), para);
    pos += para.size();
  }
}

std::vector<std::string> dividir(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::string atual;
  for (char c : s) {
    if (c == sep) { out.push_back(atual); atual.clear(); } else atual += c;
  }
  out.push_back(atual);
  return out;
}

std::vector<std::string> palavras(std::string_view s) {
  std::vector<std::string> out;
  std::string atual;
  for (char c : s) {
    if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
      if (!atual.empty()) { out.push_back(atual); atual.clear(); }
    } else atual += c;
  }
  if (!atual.empty()) out.push_back(atual);
  return out;
}

size_t contar(std::string_view s, char c) {
  size_t n = 0;
  for (char x : s) n += x == c;
  return n;
}

}  // namespace

const std::vector<Comando>& comandos() {
  static const std::vector<Comando> tabela = {
      {"linha", {"L", "LINE", "LINHA"}, "Desenhar linhas, segmento a segmento"},
      {"polilinha", {"PL", "PLINE", "POLILINHA"}, "Desenhar polilinha (C fecha)"},
      {"circulo", {"C", "CIRCLE", "CIRCULO"}, "Círculo por centro e raio"},
      {"arco", {"A", "ARC", "ARCO"}, "Arco por três pontos: início, um ponto do arco e fim"},
      {"elipse", {"EL", "ELLIPSE", "ELIPSE"}, "Elipse: centro, fim do primeiro eixo e o outro semieixo (número ou ponto)"},
      {"poligono", {"POL", "POLYGON", "POLIGONO"}, "Polígono regular inscrito: centro e um vértice (POLIGONO lados)"},
      {"carimbo", {"CARIMBO", "FOLHA", "MOLDURA", "LEGENDA", "TITLEBLOCK"}, "Folha ABNT (A0 a A4) com margens da NBR 10068 e carimbo, na escala 1:N, a partir do canto inferior esquerdo (CARIMBO A3 1000)"},
      {"pontogeo", {"PONTOGEO", "LATLON", "GEOPONTO"}, "Ponto pela latitude e longitude (graus decimais ou graus, minutos e segundos), convertido para UTM no fuso do desenho"},
      {"ponto", {"PO", "POINT", "PONTO"}, "Ponto de levantamento clicado ou digitado (x y ou x y z), numerado P1, P2... (PONTO cota)"},
      {"norte", {"NORTE", "NM", "NQ", "NORTH", "ROSA"}, "Seta do norte da quadrícula no ponto clicado, no tamanho da escala da folha (NORTE escala)"},
      {"escalagrafica", {"ESCALAGRAFICA", "EG", "BARRAESCALA", "SCALEBAR"}, "Escala gráfica (barra de 10 cm no papel) no ponto clicado (ESCALAGRAFICA escala)"},
      {"numerar", {"NUMERAR", "TCOUNT", "NUMERACAO"}, "Escreve números em sequência onde se clica, a partir de um modelo (NUMERAR Lote 7 dá Lote 7, Lote 8...; NUMERAR L-1 dá L-1, L-2...)"},
      {"textolinha", {"TEXTOLINHA", "ALINHARTEXTO", "TORIENT"}, "Gira textos para acompanhar uma linha: clique na linha e depois nos textos (nomes de rua, de rio)"},
      {"substituir", {"SUBSTITUIR", "FIND", "PROCURAR", "TROCARTEXTO"}, "Procura um trecho em todos os textos do desenho e troca por outro"},
      {"editartexto", {"ED", "DDEDIT", "TEXTEDIT", "EDITARTEXTO"}, "Trocar o conteúdo de um texto: clique nele e digite o novo"},
      {"estirar", {"S", "STRETCH", "ESTIRAR"}, "Esticar pela janela: o que ela pega estica, o que fica inteiro dentro anda (como o STRETCH)"},
      {"chamada", {"CHAMADA", "LEADER", "LE", "MLEADER", "MLD"}, "Chamada com seta: ponta, lugar do texto e o texto (usa a altura do TEXTO)"},
      {"nuvem", {"NUVEM", "REVCLOUD", "NUV"}, "Nuvem de revis\xC3\xA3o: ret\xC3\xA2ngulo de arcos por dois cantos (marca o que mudou)"},
      {"retangulo", {"REC", "RECTANG", "RECTANGLE", "RETANGULO", "RET"}, "Retângulo por dois cantos opostos (polilinha fechada)"},
      {"texto", {"T", "TEXT", "TEXTO", "DT", "DTEXT", "MT", "MTEXT"}, "Texto de uma ou mais linhas no ponto clicado (TEXTO altura rotação)"},
      {"distancia", {"DI", "DIST", "DISTANCIA"}, "Medir distância, azimute, rumo, Δx e Δy entre dois pontos"},
      {"coordenada", {"ID", "COORDENADA"}, "Ler as coordenadas de um ponto"},
      {"rotcoord", {"RCO", "ROTCOORD", "ROTULOCOORDENADA"}, "Rótulo com as coordenadas E e N de um ponto, com linha de chamada"},
      {"area", {"AA", "AREA"}, "Medir área e perímetro por pontos"},
      {"quadroareas", {"QAREAS", "QUADROAREAS", "QUADRODEAREAS"}, "Quadro de áreas: nome, área (m² e ha) e perímetro de cada contorno fechado, com o total"},
      {"centroide", {"CENTROIDE", "CENTROID", "CENTRO"}, "Ponto no centroide (centro de gravidade da \xC3\xA1rea) de cada contorno fechado selecionado, com as coordenadas"},
      {"rotuloarea", {"RAREA", "AREAROTULO", "ROTULOAREA"}, "Escrever área e perímetro no meio de contornos fechados (lotes, glebas)"},
      {"apagar", {"E", "ERASE", "APAGAR"}, "Apagar os objetos selecionados (tecla Delete)"},
      {"mover", {"M", "MOVE", "MOVER"}, "Mover objetos de um ponto base a um segundo ponto"},
      {"copiar", {"CO", "CP", "COPY", "COPIAR"}, "Copiar objetos, quantas vezes quiser"},
      {"girar", {"RO", "ROTATE", "GIRAR", "ROTACIONAR"}, "Girar objetos em torno de um ponto base"},
      {"escala", {"SC", "SCALE", "ESCALA"}, "Ampliar ou reduzir objetos a partir de um ponto base"},
      {"espelhar", {"MI", "MIRROR", "ESPELHAR"}, "Espelhar objetos por um eixo de dois pontos"},
      {"cotalinear", {"DLI", "DIMLINEAR", "COTA", "COTALINEAR"}, "Cota horizontal ou vertical (escolhida pela posição)"},
      {"cotaalinhada", {"DAL", "DIMALIGNED", "COTAALINHADA"}, "Cota alinhada, paralela aos dois pontos"},
      {"cotaangular", {"DAN", "DIMANGULAR", "COTAANGULAR"}, "Cota angular: vértice, um ponto em cada lado e a posição do arco"},
      {"cotaraio", {"DRA", "DIMRADIUS", "COTARAIO"}, "Cota de raio de círculo ou arco: clique no objeto e na posição do valor"},
      {"cotadiametro", {"DDI", "DIMDIAMETER", "COTADIAMETRO"}, "Cota de diâmetro de círculo ou arco: clique no objeto e na posição do valor"},
      {"cotaescala", {"DIMSCALE", "COTAESCALA"}, "Escala 1:N das cotas (tamanho do texto e dos traços no papel)"},
      {"cotacasas", {"DIMDEC", "COTACASAS"}, "Casas decimais das cotas"},
      {"matrizcaminho", {"MATRIZCAMINHO", "ARRAYPATH", "MATRIZPATH", "COPIARAOLONGO"}, "C\xC3\xB3pias da sele\xC3\xA7\xC3\xA3o a cada tanto ao longo de um caminho (MATRIZCAMINHO dist\xC3\xA2ncia), como postes numa rua"},
      {"matriz", {"AR", "ARRAY", "MATRIZ", "ARRANJO"}, "Copiar em matriz retangular (linhas e colunas) ou polar (em volta de um centro)"},
      {"deslocar", {"O", "OFFSET", "DESLOCAR", "EQUIDISTANTE"}, "Cópia paralela a uma distância (offset)"},
      {"aparar", {"TR", "TRIM", "APARAR", "CORTAR"}, "Aparar o trecho clicado entre as interseções (sem corte, apaga)"},
      {"estender", {"EX", "EXTEND", "ESTENDER", "PROLONGAR"}, "Estender a ponta de linha, arco ou polilinha até o próximo objeto"},
      {"concordar", {"F", "FILLET", "CONCORDAR", "CONCORDANCIA"}, "Concordar duas linhas com um arco (R = raio; raio 0 faz o canto)"},
      {"chanfrar", {"CHA", "CHAMFER", "CHANFRAR", "CHANFRO"}, "Chanfrar duas linhas (D = distâncias)"},
      {"quebrar", {"BR", "BREAK", "QUEBRAR", "INTERROMPER"}, "Quebrar um objeto entre dois pontos (@ no segundo = quebra no ponto)"},
      {"quebrarponto", {"BREAKATPOINT", "QUEBRARPONTO", "QP"}, "Quebrar um objeto em dois, num ponto"},
      {"dividir", {"DIV", "DIVIDE", "DIVIDIR"}, "Pontos que dividem linha, polilinha, arco ou círculo em partes iguais (DIVIDIR partes)"},
      {"sobreposicao", {"SOBREPOSICAO", "SOBREPOR"}, "Quanto de cada área (lote) cai dentro de contornos de referência (APP, reserva legal): selecione as áreas, Enter, clique nas referências, Enter"},
      {"buffer", {"BUFFER", "AREAEMVOLTA"}, "Área fechada em volta de linhas, pontos e contornos (BUFFER distância), unindo as sobreposições: polígono da APP"},
      {"faixa", {"FAIXA", "BUFFERLINHA"}, "Faixa dos dois lados de linhas, polilinhas e arcos, ou círculo em volta de pontos (FAIXA distância): APP de rio e de nascente, faixa de domínio"},
      {"estacas", {"ESTACAS", "ESTAQUEAMENTO"}, "Estaqueamento do eixo: traço e número de cada estaca (ESTACAS intervalo, 20 por padrão), com a estaca final fracionária"},
      {"medir", {"ME", "MEASURE", "MEDIR", "ESTAQUEAR"}, "Pontos a cada distância ao longo de linha, polilinha, arco ou círculo (MEDIR distância; 20 = estacas)"},
      {"azdist", {"AZDIST", "AZD", "AZIMUTEDISTANCIA", "ROTULARLINHAS", "RUMOS"}, "Azimute (ou rumo) e distância escritos em cada lado reto das linhas e polilinhas selecionadas (AZDIST altura R)"},
      {"explodir", {"X", "EXPLODE", "EXPLODIR", "DECOMPOR"}, "Explodir polilinhas em linhas e arcos"},
      {"alongar", {"LEN", "LENGTHEN", "ALONGAR"}, "Alongar ou encurtar a ponta clicada de linha, arco ou polilinha (ALONGAR distância; negativa encurta)"},
      {"inverter", {"INV", "REVERSE", "INVERTER"}, "Inverter o sentido de linhas e polilinhas (o fim vira o início)"},
      {"contorno", {"CONTORNO", "BOUNDARY", "BO"}, "Polilinha fechada em volta da área onde você clica, formada pelas linhas do desenho (com ilhas)"},
      {"simplificar", {"SIMPLIFICAR", "SIMPLIFY", "SIMP"}, "Tira vértices desnecessários de polilinhas (Douglas-Peucker): SIMPLIFICAR tolerância"},
      {"uniao", {"UNIAO", "UNION", "UNI"}, "Junta contornos fechados (polilinhas fechadas, círculos) numa área só"},
      {"intersecao", {"INTERSECAO", "INTERSECT", "IN"}, "Deixa só a parte comum de contornos fechados"},
      {"subtrair", {"SUBTRAIR", "SUBTRACT", "SU"}, "Tira de uma área os contornos escolhidos: selecione a área, Enter, clique nos contornos a tirar, Enter"},
      {"unir", {"J", "JOIN", "UNIR", "JUNTAR"}, "Unir linhas, arcos e polilinhas que se tocam pelas pontas"},
      {"hachura", {"H", "HATCH", "BH", "BHATCH", "HACHURA", "HACHURAR"}, "Hachurar contornos fechados selecionados (H ângulo espaçamento X/S; ilhas ficam vazias)"},
      {"memorial", {"MEMORIAL", "MD", "QUADRO", "MEMORIALDESCRITIVO"}, "Memorial descritivo e quadro de vértices da polilinha fechada selecionada (MEMORIAL nome)"},
      {"tin", {"TIN", "SUPERFICIE", "TRIANGULAR"}, "Superfície TIN (Delaunay) dos pontos selecionados, como linhas na camada TIN (TIN aresta máxima)"},
      {"curvas", {"CURVAS", "CN", "CURVASDENIVEL", "CONTOUR"}, "Curvas de nível dos pontos selecionados (CURVAS intervalo mestra-a-cada aresta-máxima)"},
      {"volume", {"VOLUME", "VOL", "CORTEATERRO", "TERRAPLENAGEM"}, "Corte e aterro dos pontos selecionados até uma cota (VOLUME cota aresta-máxima; sem cota, a de equilíbrio)"},
      {"perfil", {"PERFIL", "PERFILLONGITUDINAL", "PROFILE", "PF"}, "Perfil do terreno ao longo de uma linha ou polilinha, com os pontos selecionados (PERFIL exagero-vertical aresta-máxima)"},
      {"secoes", {"SECOES", "SEÇÕES", "SECAO", "SECOESTRANSVERSAIS", "SECTIONS", "ST"}, "Seções transversais ao eixo selecionado, com os pontos (SECOES meia-largura intervalo exagero aresta-máxima)"},
      {"rampa", {"RAMPA", "GREIDE", "DECLIVE"}, "Entre dois pontos com cota: distância horizontal, diferença de nível, inclinação (%, graus e 1:n) e distância inclinada"},
      {"declividade", {"DECLIVIDADE", "DECL", "SLOPE", "INCLINACAO", "MAPADECLIVIDADE"}, "Mapa de declividade dos pontos selecionados por classe de relevo da Embrapa, com áreas e APP > 45° (DECLIVIDADE aresta-máxima)"},
      {"rotulos", {"ROTULOS", "RÓTULOS", "ROTULAR", "ROT", "LABELS", "COGOLABEL"}, "Rótulos de número, cota e descrição dos pontos selecionados (ROTULOS altura)"},
      {"marcacentro", {"MARCACENTRO", "CENTERMARK", "DIMCENTER", "DCE", "MC"}, "Marca de centro: cruz pelo centro do c\xC3\xADrculo ou arco clicado (v\xC3\xA1rios cliques; Enter conclui)"},
      {"incluirvertice", {"INCLUIRVERTICE", "ADDVERTEX", "IV"}, "Inclui um vértice na polilinha, no ponto clicado do trecho (vários cliques; Enter conclui)"},
      {"tirarvertice", {"TIRARVERTICE", "REMOVEVERTEX", "TV"}, "Tira o vértice clicado da polilinha; o trecho que fica é reto (vários cliques; Enter conclui)"},
      {"angulos", {"ANGULOS", "ÂNGULOS", "ANGINT", "ANGULOSINTERNOS"}, "Escreve o ângulo interno em cada vértice dos polígonos selecionados e confere a soma"},
      {"quebrartodos", {"QUEBRARTODOS", "BREAKALL", "QT"}, "Quebra linhas, arcos e polilinhas abertas da seleção onde se cruzam (útil antes de CONTORNO e em redes)"},
      {"elevacao", {"ELEVACAO", "ELEVA\xC3\x87\xC3\x83O", "ELEV", "COTAZ"}, "D\xC3\xA1 a cota (Z) aos pontos, linhas e polilinhas selecionados (ELEVACAO cota), como ao digitalizar curvas de n\xC3\xADvel"},
      {"maiusculas", {"MAIUSCULAS", "MAIÚSCULAS", "TCASE", "CAIXAALTA"}, "Passa os textos selecionados para mai\xC3\xBA" "sculas, mantendo os acentos"},
      {"minusculas", {"MINUSCULAS", "MINÚSCULAS", "CAIXABAIXA"}, "Passa os textos selecionados para min\xC3\xBA" "sculas, mantendo os acentos"},
      {"alinhartextos", {"ALINHARTEXTOS", "TEXTALIGN", "ALINHARTX"}, "Alinha os textos selecionados em coluna (V, mesmo x) ou em linha (H, mesmo y) pelo ponto clicado"},
      {"incrementar", {"INCREMENTAR", "RENUMERAR", "TINC"}, "Soma n ao n\xC3\xBAmero de cada texto selecionado (INCREMENTAR 1: Lote 7 vira Lote 8)"},
      {"somartextos", {"SOMARTEXTOS", "SOMAR", "SOMA"}, "Soma os n\xC3\xBAmeros dos textos selecionados (\xC3\xA1reas, volumes) e escreve o total onde se clica"},
      {"rotacaotexto", {"ROTACAOTEXTO", "ROTAÇÃOTEXTO", "GIRARTEXTO", "ROTTEXTO"}, "Muda a rota\xC3\xA7\xC3\xA3o dos textos selecionados (ROTACAOTEXTO \xC3\xA2ngulo; 0 deixa na horizontal), sem tirar do lugar"},
      {"alturatexto", {"ALTURATEXTO", "SCALETEXT", "ALTTEXTO"}, "Muda a altura dos textos selecionados (ALTURATEXTO altura), sem tirar do lugar"},
      {"duplicados", {"OVERKILL", "DUPLICADOS", "LIMPARDUP"}, "Apaga objetos repetidos (mesmo tipo, camada, cor e posição), comum em arquivos importados"},
      {"vertices", {"VERTICES", "VÉRTICES", "PONTOSVERTICES"}, "Cria um ponto numerado (V1, V2...) em cada vértice das linhas e polilinhas selecionadas"},
      {"tabelapontos", {"TABELAPONTOS", "TABPONTOS", "TP", "QUADROPONTOS", "POINTTABLE"}, "Tabela de pontos (número, E, N, cota, descrição) dos pontos selecionados, ao lado do desenho (TABELAPONTOS altura)"},
      {"grade", {"GRADE", "GRADECOORDENADAS", "QUADRICULA", "GRID", "MALHA"}, "Grade de coordenadas E/N sobre os objetos selecionados, com moldura e rótulos (GRADE intervalo C/L)"},
      {"zoom", {"Z", "ZOOM"}, "Z E enquadra tudo; Z + aproxima; Z - afasta"},
      {"desfazer", {"U", "UNDO", "DESFAZER"}, "Desfazer a última alteração (Ctrl+Z)"},
      {"refazer", {"REDO", "REFAZER"}, "Refazer o que foi desfeito (Ctrl+Y)"},
      {"abrir", {"OPEN", "ABRIR"}, "Abrir um projeto .alvs ou um desenho DXF (Ctrl+O)"},
      {"salvar", {"SAVE", "QSAVE", "SALVAR"}, "Salvar no arquivo atual, projeto .alvs ou DXF (Ctrl+S)"},
      {"salvarcomo", {"SAVEAS", "SALVARCOMO"}, "Salvar com outro nome ou formato (Ctrl+Shift+S)"},
      {"exportar", {"EXPORTAR", "EXPORT", "PLOT", "PLOTAR", "IMPRIMIR"}, "Exportar a folha em PDF, SVG ou PNG (Ctrl+P)"},
      {"imagem", {"IMAGEM", "IMAGE", "IMAGEATTACH", "ANEXAR"}, "Inserir imagem de fundo: TIFF, GeoTIFF, PNG ou JPG (com .tfw/.jgw)"},
      {"importar", {"IMPORTAR", "IMPORT", "GIS"}, "Importar Shapefile, GeoPackage, GeoJSON, KML ou KMZ (lat/long vira UTM SIRGAS 2000)"},
      {"listar", {"LI", "LIST", "LISTAR", "PROPRIEDADES"}, "Mostrar tipo, camada, medidas e atributos dos objetos selecionados"},
      {"exportargis", {"EXPORTARGIS", "EXPGIS", "SHP", "GPKG", "GEOJSON", "KML"}, "Exportar para Shapefile, GeoPackage, GeoJSON ou KML (selecionados ou tudo)"},
      {"vista3d", {"VISTA3D", "3D", "ORBITA", "3DORBIT"}, "Abrir a vista 3D das paredes (arraste para girar, roda para aproximar)"},
      {"exportarobj", {"EXPORTAROBJ", "OBJ"}, "Exportar o modelo 3D das paredes em OBJ"},
      {"fuso", {"FUSO", "ZONA", "UTM"}, "Ver ou definir o fuso UTM do desenho (ex.: FUSO 23S)"},
      {"copiarcamada", {"COPIARCAMADA", "COPYTOLAYER", "CPCAMADA"}, "Copia os objetos selecionados para outra camada, no mesmo lugar (COPIARCAMADA nome)"},
      {"abrirpl", {"ABRIRPL", "PLABRIR", "OPENPL"}, "Abre as polilinhas fechadas selecionadas: o fechamento vira um \xC3\xBAltimo v\xC3\xA9rtice repetido no come\xC3\xA7o"},
      {"comodo", {"COMODO", "C\xC3\x94MODO", "AMBIENTE", "ROOM"}, "Nome e \xC3\xA1rea do c\xC3\xB4modo: clique dentro dele, na camada COMODOS"},
      {"porta", {"PORTA", "DOOR"}, "Porta no eixo da parede: abre o v\xC3\xA3o no eixo e desenha a folha e o giro, na camada PORTAS"},
      {"janela", {"JANELA", "WINDOW", "JAN"}, "Janela no eixo da parede: abre o v\xC3\xA3o no eixo e desenha as linhas da janela, na camada JANELAS"},
      {"parede", {"PAREDE", "PAREDES", "WALL"}, "Paredes com espessura a partir do eixo (linhas e polilinhas selecionadas), na camada PAREDES"},
      {"pavimento", {"PAVIMENTO", "PAV", "ANDAR", "FLOOR"}, "Andar em que PAREDE, LAJE e TELHADO trabalham (PAVIMENTO 2 = primeiro andar acima do t\xC3\xA9rreo)"},
      {"laje", {"LAJE", "LAJES", "SLAB"}, "Laje sobre as paredes a partir de contornos fechados selecionados (LAJE espessura), na camada LAJES"},
      {"telhado", {"TELHADO", "COBERTURA", "ROOF"}, "Telhado de quatro \xC3\xA1guas a partir de contornos fechados selecionados (TELHADO inclina\xC3\xA7\xC3\xA3o em %), na camada TELHADOS"},
      {"fecharpl", {"FECHARPL", "FECHAR", "PLFECHAR", "CLOSEPL"}, "Fecha as polilinhas abertas selecionadas (liga o \xC3\xBAltimo v\xC3\xA9rtice ao primeiro), como o PEDIT Fechar"},
      {"contar", {"CONTAR", "COUNT", "QUANTOS"}, "Conta os objetos selecionados por camada e por tipo (ex.: quantas \xC3\xA1rvores, quantos postes)"},
      {"semelhantes", {"SEMELHANTES", "SELECTSIMILAR", "SELSEMELHANTES", "SS"}, "Clique num objeto: seleciona todos do mesmo tipo e da mesma camada"},
      {"isolar", {"ISOLAR", "LAYISO", "ISOLARCAMADA"}, "Deixa vis\xC3\xADveis s\xC3\xB3 as camadas dos objetos selecionados (DESISOLAR volta)"},
      {"desisolar", {"DESISOLAR", "LAYUNISO"}, "Religa as camadas que o ISOLAR desligou"},
      {"camadaobj", {"CAMADAOBJ", "LAYMCUR", "CAMADADOOBJETO"}, "Torna atual a camada do objeto clicado"},
      {"desligarcamada", {"DESLIGARCAMADA", "LAYOFF", "DESLCAMADA"}, "Desliga a camada de cada objeto clicado"},
      {"travarcamada", {"TRAVARCAMADA", "LAYLCK", "TRAVACAMADA"}, "Trava a camada de cada objeto clicado"},
      {"ligarcamadas", {"LIGARCAMADAS", "LAYON", "LIGARTODAS"}, "Liga todas as camadas"},
      {"destravarcamadas", {"DESTRAVARCAMADAS", "DESTRAVARTODAS", "LAYULKALL"}, "Destrava todas as camadas"},
      {"selcor", {"SELCOR", "SELECIONARCOR"}, "Seleciona pela cor (SELCOR 1 ou SELCOR PORCAMADA); com sele\xC3\xA7\xC3\xA3o feita, filtra dentro dela"},
      {"inverterselecao", {"INVERTERSELECAO", "INVERTERSEL", "SELINVERTER", "INVSEL"}, "Inverte a sele\xC3\xA7\xC3\xA3o: seleciona tudo o que n\xC3\xA3o estava selecionado"},
      {"seltipo", {"SELTIPO", "SELECIONARTIPO", "QSELECT"}, "Seleciona por tipo (SELTIPO TEXTO); com sele\xC3\xA7\xC3\xA3o feita, filtra dentro dela"},
      {"selcamada", {"SELCAMADA", "SELECIONARCAMADA", "LAYSEL"}, "Seleciona todos os objetos de uma camada (SELCAMADA nome)"},
      {"limparcamadas", {"LIMPARCAMADAS", "PURGE", "PU", "LIMPAR"}, "Apaga as camadas vazias (sem objetos), menos a 0 e a atual"},
      {"camada", {"LA", "LAYER", "CAMADA", "CAMADAS"}, "Camadas: lista; N cria, A torna atual, COR, DESL/LIG, TRAVA/DESTRAVA, PARA (move os selecionados)"},
      {"dividirarea", {"DIVIDIRAREA", "DESMEMBRAR", "SPLITAREA"}, "Divide um lote por uma reta paralela à direção dada, deixando a área pedida de um lado (DIVIDIRAREA m²)"},
      {"alinhar", {"AL", "ALIGN", "ALINHAR"}, "Move e gira (e, se quiser, escala) por dois pares de pontos: origem e destino"},
      {"copiarprop", {"MA", "MATCHPROP", "COPIARPROP", "PINCEL"}, "Copia camada, cor e altura de texto de um objeto modelo: selecione os que vão mudar, Enter, clique no modelo"},
      {"cor", {"COR", "COLOR", "COLOUR"}, "Cor dos objetos novos, ou dos selecionados (1 a 255 ou DACAMADA)"},
      {"aderir", {"OS", "OSNAP", "ADERIR"}, "Ligar ou desligar a aderência (F3); OS PER, OS TAN, OS PRO... liga ou desliga cada modo"},
      {"orto", {"ORTHO", "ORTO"}, "Ligar ou desligar o modo ortogonal (F8)"},
      {"aprender", {"APRENDER", "LICOES", "TUTORIAL"}, "Abrir as lições: uso do programa, desenho geométrico, topografia e mais (F1)"},
      {"ajuda", {"?", "HELP", "AJUDA"}, "Mostrar a lista de comandos"},
  };
  return tabela;
}

std::optional<ComandoDigitado> resolverComando(std::string_view texto) {
  auto partes = palavras(texto::maiusculaSemAcento(texto));
  if (partes.empty()) return std::nullopt;
  for (const auto& c : comandos()) {
    for (const auto& a : c.apelidos) {
      if (a == partes[0]) {
        const auto orig = palavras(texto);
        return ComandoDigitado{c.id, std::vector<std::string>(partes.begin() + 1, partes.end()),
                               std::vector<std::string>(orig.begin() + std::min<long>(1, long(orig.size())), orig.end())};
      }
    }
  }
  return std::nullopt;
}

std::optional<std::pair<double, double>> lerLatLon(std::string_view entrada) {
  // Símbolos de grau, minuto e segundo viram espaço; as letras de hemisfério fecham cada coordenada.
  std::string t(entrada);
  for (const char* sim : {"\xC2\xBA", "\xC2\xB0", "\xE2\x80\xB2", "\xE2\x80\xB3"}) trocarTodos(t, sim, " ");
  for (char& c : t) if (c == '\'' || c == '"' || c == ';' || c == '\t') c = ' ';
  std::vector<std::string> pedacos;
  std::string atual;
  auto fechar = [&] { if (!atual.empty()) pedacos.push_back(atual), atual.clear(); };
  for (char c : t) {
    const char u = char(std::toupper(static_cast<unsigned char>(c)));
    if (c == ' ') fechar();
    else if (u == 'N' || u == 'S' || u == 'E' || u == 'W' || u == 'L' || u == 'O') { fechar(); pedacos.push_back(std::string(1, u)); }
    else atual += c;
  }
  fechar();
  std::optional<double> latL, lonL;  // valores fechados por letra
  std::vector<double> numeros;
  for (const auto& p : pedacos) {
    if (p.size() == 1 && std::string("NSEWLO").find(p[0]) != std::string::npos) {
      if (numeros.empty() || numeros.size() > 3) return std::nullopt;
      double v = 0, f = 1;
      for (double n : numeros) { if (!(n >= 0)) return std::nullopt; v += n / f; f *= 60; }
      if (p[0] == 'S' || p[0] == 'W' || p[0] == 'O') v = -v;
      auto& alvo = (p[0] == 'N' || p[0] == 'S') ? latL : lonL;  // N e S marcam a latitude; as outras, a longitude
      if (alvo) return std::nullopt;
      alvo = v;
      numeros.clear();
      continue;
    }
    const double n = numeroDigitado(p);
    if (!std::isfinite(n)) return std::nullopt;
    numeros.push_back(n);
  }
  double lat, lon;
  if (latL || lonL) {
    if (!latL || !lonL || !numeros.empty()) return std::nullopt;
    lat = *latL;
    lon = *lonL;
  } else {
    if (numeros.size() != 2) return std::nullopt;
    lat = numeros[0];
    lon = numeros[1];
  }
  if (std::abs(lat) > 90 || std::abs(lon) > 180) return std::nullopt;
  return std::pair{lat, lon};
}

double numeroDigitado(std::string_view entrada) {
  std::string t;
  for (char c : entrada) if (c != ' ' && c != '\t') t += c;
  trocarTodos(t, "\xE2\x88\x92", "-");  // sinal de menos tipográfico (U+2212)
  if (!t.empty() && t[0] == '+') t.erase(0, 1);
  if (t.empty()) return NaN;
  static const std::regex milhar(R"(^-?\d{1,3}(\.\d{3})+$)");
  static const std::regex final(R"(^-?(\d+\.?\d*|\.\d+)$)");
  if (t.find(',') != std::string::npos) {
    if (contar(t, ',') > 1) return NaN;
    const std::string inteiro = t.substr(0, t.find(','));
    if (inteiro.find('.') != std::string::npos && !std::regex_match(inteiro, milhar)) return NaN;
    std::string u;
    for (char c : t) if (c != '.') u += (c == ',' ? '.' : c);
    t = u;
  } else if (contar(t, '.') > 1) {
    if (!std::regex_match(t, milhar)) return NaN;
    std::string u;
    for (char c : t) if (c != '.') u += c;
    t = u;
  }
  if (!std::regex_match(t, final)) return NaN;
  double v;
  return texto::lerDouble(t, v) ? v : NaN;
}

double interpretarAngulo(std::string_view entrada) {
  std::string s(entrada);
  trocarTodos(s, "\xC2\xB0", "D");      // °
  trocarTodos(s, "\xC2\xBA", "D");      // º
  trocarTodos(s, "\xE2\x80\xB2", "'");  // ′
  trocarTodos(s, "\xE2\x80\x99", "'");  // ’
  trocarTodos(s, "`", "'");
  trocarTodos(s, "\xE2\x80\xB3", "\"");  // ″
  trocarTodos(s, "\xE2\x80\x9D", "\"");  // ”
  trocarTodos(s, "''", "\"");
  s = texto::maiusculaSemAcento(s);
  std::string t;
  for (char c : s) if (c != ' ' && c != '\t') t += c;
  if (t.empty()) return NaN;

  std::string quad;
  std::smatch m;
  static const std::regex rumoAntes(R"(^([NS])(.+?)([ELWO])$)");
  static const std::regex rumoDepois(R"(^(.+?)(NE|SE|SW|SO|NW|NO)$)");
  if (std::regex_match(t, m, rumoAntes)) {
    quad = m[1].str() + ((m[3] == "E" || m[3] == "L") ? "E" : "W");
    t = m[2].str();
  } else if (std::regex_match(t, m, rumoDepois)) {
    const std::string q = m[2].str();
    quad = std::string(1, q[0]) + (q[1] == 'E' ? "E" : "W");
    t = m[1].str();
  }
  static const std::regex angulo(R"re(^(\d+(?:[.,]\d+)?)(?:D(?:(\d+(?:[.,]\d+)?)'(?:(\d+(?:[.,]\d+)?)")?)?)?$)re");
  if (!std::regex_match(t, m, angulo)) return NaN;
  auto num = [](const std::ssub_match& g) {
    if (!g.matched) return 0.0;
    std::string v = g.str();
    for (auto& c : v) if (c == ',') c = '.';
    double d = 0;
    texto::lerDouble(v, d);
    return d;
  };
  const double min = num(m[2]), seg = num(m[3]);
  if (min >= 60 || seg >= 60) return NaN;
  const double a = num(m[1]) + min / 60 + seg / 3600;
  if (quad.empty()) return a <= 360 ? std::fmod(a, 360.0) : NaN;
  if (a > 90) return NaN;
  const double az = quad == "NE" ? a : quad == "SE" ? 180 - a : quad == "SW" ? 180 + a : 360 - a;
  return std::fmod(az, 360.0);
}

PontoDigitado interpretarPonto(std::string_view texto, std::optional<geo::Vec2> anterior, bool utm) {
  PontoDigitado r;
  std::string s(texto::aparar(texto));
  if (s.empty()) { r.erro = "Nada digitado."; return r; }
  const bool relativo = s[0] == '@';
  if (relativo) s = std::string(texto::aparar(std::string_view(s).substr(1)));

  if (s.find('<') != std::string::npos) {
    if (!anterior) { r.erro = "A forma distância<azimute parte do ponto anterior: marque ou digite antes o primeiro ponto."; return r; }
    auto partes = dividir(s, '<');
    if (partes.size() != 2) { r.erro = "Use distância<azimute, por exemplo @241,67<94°16'17\"."; return r; }
    const double dist = numeroDigitado(partes[0]);
    const double az = interpretarAngulo(partes[1]);
    if (!(dist > 0)) { r.erro = "Distância inválida. Exemplo: @241,67<94°16'17\"."; return r; }
    if (!std::isfinite(az)) { r.erro = "Azimute ou rumo inválido. Exemplos: 94°16'17\", 94,2714 ou N 85°43' E."; return r; }
    const double a = geo::rad(az);
    r.ok = true;
    r.p = {anterior->x + dist * std::sin(a), anterior->y + dist * std::cos(a)};
    r.forma = "polar";
    r.dist = dist;
    r.azimute = az;
    return r;
  }

  std::vector<std::string> campos;
  if (s.find(';') != std::string::npos) campos = dividir(s, ';');
  else if (s.find_first_of(" \t") != std::string::npos) campos = palavras(s);
  else if (contar(s, ',') == 1) campos = dividir(s, ',');
  else campos = {s};
  std::vector<std::string> limpos;
  for (auto& c : campos) {
    auto a = texto::aparar(c);
    if (!a.empty()) limpos.emplace_back(a);
  }
  if (limpos.size() != 2) { r.erro = "Digite dois valores: x e y (Este e Norte), @Δx Δy ou distância<azimute."; return r; }
  const double a = numeroDigitado(limpos[0]), b = numeroDigitado(limpos[1]);
  if (!std::isfinite(a) || !std::isfinite(b)) { r.erro = "Número inválido. Use vírgula ou ponto decimal."; return r; }
  if (relativo) {
    if (!anterior) { r.erro = "Não há ponto anterior para a entrada relativa (@)."; return r; }
    r.ok = true;
    r.p = {anterior->x + a, anterior->y + b};
    r.forma = "relativo";
    return r;
  }
  double e = a, n = b;
  if (utm) {
    if (a > 1000000 && b < 1000000) { e = b; n = a; }
    if (!(e >= 100000 && e <= 900000) || !(n >= 0 && n <= 10000000)) {
      r.erro = "Coordenadas fora da faixa UTM: Este de 100.000 a 900.000 m e Norte de 0 a 10.000.000 m.";
      return r;
    }
  }
  r.ok = true;
  r.p = {e, n};
  r.forma = "absoluto";
  return r;
}

Medida medir(geo::Vec2 a, geo::Vec2 b, std::optional<double> za, std::optional<double> zb) {
  Medida m;
  m.dx = b.x - a.x;
  m.dy = b.y - a.y;
  m.dist = std::hypot(m.dx, m.dy);
  m.azimute = m.dist > 0 ? geo::graus(std::atan2(m.dx, m.dy)) : NaN;
  if (m.azimute < 0) m.azimute += 360;
  if (za && zb) {
    m.dz = *zb - *za;
    m.inclinada = std::hypot(m.dist, *m.dz);
    m.declividade = m.dist > 0 ? (*m.dz / m.dist) * 100 : NaN;
  }
  return m;
}

geo::Vec2 ortogonal(geo::Vec2 anterior, geo::Vec2 p) {
  return std::abs(p.x - anterior.x) >= std::abs(p.y - anterior.y) ? geo::Vec2{p.x, anterior.y} : geo::Vec2{anterior.x, p.y};
}

}  // namespace alvs::cmd
