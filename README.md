# ALVS CAD

CAD desktop para Windows e macOS, no padrão de operação do AutoCAD/Civil 3D, com civil, GIS e
conferência automática no mesmo programa. Sucessor do ALVS Infra 0.3 (versão web).

Plano completo (levantamento, arquitetura e roadmap): [ALVS CAD: levantamento e plano](https://claude.ai/artifact/PkaLkYy2qJARQPwgVjV9xr).

**Situação: fase 1, fundação.** Esta é a primeira versão do núcleo nativo.

## O que já faz

- **Núcleo C++20 sem bibliotecas externas além do SQLite embutido** (`core/`):
  - Geometria analítica: interseções de retas, segmentos e circunferências, circunferência por 3 pontos,
    mediatriz, bissetriz, tangentes por um ponto e tangentes comuns a duas circunferências, concordância
    (FILLET), divisão de segmentos, polígonos regulares inscritos e circunscritos, elipse e parábola.
  - Polígonos: área de Gauss com origem local (exata em coordenadas UTM), perímetro, centroide,
    ponto interno, lados que se cruzam; azimute, rumo e graus/minutos/segundos.
  - UTM no SIRGAS 2000 (séries de Krüger), fator de escala, convergência e EPSG, conferidos contra os
    vetores do pyproj herdados do ALVS Infra 0.3.
  - Documento com camadas e desfazer/refazer por transação (guarda só o que mudou), e índice espacial
    (grade com espalhamento) para achar objetos por região sem varrer o desenho.
  - Edição: transformações (mover, girar, escala, espelhar com texto legível), distância de um ponto a
    cada objeto, seleção por janela e por cruzamento, e cópia paralela (offset) de linha, círculo, arco
    e polilinha com cantos vivos e trechos curvos.
  - Aparar (TRIM) linha, arco, círculo e polilinha, aberta ou fechada, com trechos curvos; estender (EXTEND)
    linha, arco e polilinha até o próximo objeto; concordar (FILLET) e chanfrar (CHAMFER) duas linhas, ou todos os vértices de uma polilinha (clique nela).
  - Texto (T/TEXTO altura rotação): uma ou mais linhas no ponto clicado, cada Enter desce uma linha (como o DTEXT);
    editar texto (ED/DDEDIT): clique no texto e digite o novo conteúdo;
    substituir (SUBSTITUIR/FIND): troca um trecho em todos os textos do desenho de uma vez (camadas travadas ficam);
    texto acompanhando a linha (TEXTOLINHA): clique numa linha, polilinha ou arco e depois nos textos, que giram
    para a mesma direção, sempre legíveis (nomes de rua, de rio);
    rotação dos textos selecionados (ROTACAOTEXTO ângulo; 0 deixa na horizontal), sem tirar do lugar;
    alinhar textos (ALINHARTEXTOS V ou H): põe os textos selecionados em coluna (mesmo x) ou em linha (mesmo y)
    pelo ponto clicado;
    renumerar (INCREMENTAR n): soma n ao número de cada texto selecionado, mantendo zeros (P-009 vira P-010);
    somar textos (SOMARTEXTOS): soma o último número de cada texto selecionado (áreas, volumes; aceita 1.234,56)
    e escreve o total onde se clica;
    maiúsculas e minúsculas (MAIUSCULAS/TCASE, MINUSCULAS): trocam a caixa dos textos selecionados, mantendo os acentos;
    numerar (NUMERAR/TCOUNT): escreve números em sequência onde se clica, a partir de um modelo
    (NUMERAR Lote 7 dá Lote 7, Lote 8...; NUMERAR L-1 dá L-1, L-2...);
    retângulo (REC/RET) por dois cantos, também com @largura altura.
  - Nuvem de revisão (NUVEM/REVCLOUD): retângulo de arcos para fora por dois cantos, para marcar o que mudou na
    prancha; digite um número antes do primeiro canto para mudar o comprimento do arco (0 = automático).
  - Círculo (C/CIRCLE) por centro e raio, ou pelas opções 2P (as duas pontas de um diâmetro), 3P (três pontos) e
    TTR (tangente a dois objetos, linha, círculo ou arco, com o raio digitado; vale o lado onde se clicou).
  - Marca de centro (MC/CENTERMARK): clique em círculos ou arcos e cada um ganha a cruz das linhas de centro,
    passando um pouco além da borda.
  - U dentro da linha (L), da polilinha (PL) e da área (AREA) desfaz só o último ponto e continua no comando.
  - Polilinha com arcos (PL, depois A): cada ponto faz um arco tangente ao trecho anterior (como o PLINE do
    AutoCAD); L volta aos trechos retos. O trecho de fechamento é reto. Enquanto se desenha, a prévia já mostra o
    arco até o cursor.
  - Arco (A/ARCO) por três pontos (início, ponto do arco, fim) ou, com a opção C, por centro, início e fim (sentido
    anti-horário), e polígono regular (POL/POLIGONO lados) inscrito,
    por centro e vértice ou raio digitado; com C, circunscrito (centro e meio de um lado), e com L, pelas duas
    pontas de um lado (o polígono fica à esquerda).
  - Elipse (EL/ELIPSE): centro, fim do primeiro eixo e o outro semieixo (digitado ou clicado); mostra área e perímetro.
  - Listar (LI/LIST): tipo, camada, medidas e atributos de cada objeto selecionado (polilinha com trechos curvos
    conta o arco, não a corda) e, com mais de um, o total: comprimentos e áreas somados.
  - Altura de texto (ALTURATEXTO altura, ou SCALETEXT): os textos selecionados passam à altura dada, sem sair do
    lugar e sem mudar a rotação; o que não é texto fica como estava.
  - Incluir e tirar vértice (IV/INCLUIRVERTICE e TV/TIRARVERTICE): cada clique num trecho da polilinha inclui um
    vértice ali, e cada clique num vértice o tira (o trecho que fica é reto); Enter conclui, U desfaz um por vez.
  - Quebrar nas interseções (QT/QUEBRARTODOS, ou BREAKALL): linhas, arcos e polilinhas abertas da seleção são
    quebrados onde se cruzam ou se tocam em T; bom para redes e antes do CONTORNO. Círculos e contornos fechados
    cortam os outros, mas ficam inteiros.
  - Chamada (LE/LEADER/CHAMADA): clique na ponta da seta e onde fica o texto, e digite o texto; sai uma seta fechada
    (proporção 1:3, como pede a NBR), a linha com patamar horizontal e o texto ao lado, na altura do comando TEXTO.
  - Ângulos internos (ANGULOS): em cada vértice dos polígonos selecionados escreve o ângulo interno (graus, minutos
    e segundos), por dentro e na bissetriz, na camada ANGULOS, e confere a soma com (n − 2) × 180°.
  - Matriz (AR/ARRAY): retangular (linhas, colunas e espaçamentos) e polar (centro, itens, ângulo).
    MATRIZCAMINHO distância (ARRAYPATH) copia a seleção a cada tanto ao longo de uma linha, polilinha, arco ou
    círculo (postes numa rua, estacas numa cerca).
  - Cotas (DLI/DIMLINEAR e DAL/DIMALIGNED) no estilo da NBR 10126: linhas de chamada afastadas, traços oblíquos e valor com vírgula decimal; DIMSCALE N ajusta à escala 1:N da folha e DIMDEC n às casas decimais.
  - Cota angular (DAN/DIMANGULAR): vértice, um ponto em cada lado e a posição do arco; cota o ângulo em que a posição está (até o replementar), em graus.
  - Cotas de raio (DRA/DIMRADIUS) e de diâmetro (DDI/DIMDIAMETER) de círculos e arcos, com setas e "R" ou "Ø" antes do valor.
  - Quebrar (BR/BREAK; @ no segundo ponto quebra no ponto; QP/BREAKATPOINT) e unir (J/JOIN): linhas colineares viram uma linha; linhas, arcos e polilinhas abertas encadeados viram uma polilinha.
  - Explodir (X/EXPLODE): polilinhas viram linhas e arcos, na mesma camada e cor.
  - Alongar (LEN/ALONGAR distância): soma (ou, negativa, tira) a distância na ponta clicada de linhas, arcos e polilinhas abertas.
  - Inverter (INV/REVERSE): troca o sentido de linhas e polilinhas, mantendo as curvas (antes de PERFIL, DIVIDIR ou MEDIR).
  - Dividir (DIV/DIVIDE partes) e medir (ME/MEASURE distância): pontos em partes iguais ou a cada distância ao
    longo de linhas, polilinhas (com trechos curvos), arcos e círculos; MEDIR 20 marca as estacas de um eixo.
  - Faixa (FAIXA distância): paralelas dos dois lados de linhas, polilinhas, arcos e círculos, e círculo em volta de
    pontos, numa camada própria ("FAIXA 30,00 m"): APP de curso d'água e de nascente, faixa de domínio, servidão.
  - Buffer (BUFFER distância): área fechada em volta de linhas (pontas arredondadas), pontos e contornos, unindo o que se
    sobrepõe, com a área em m² e hectares (polígono da APP de rios e nascentes). Usa o Clipper (licença Boost).
  - Contorno (CONTORNO): clique dentro de uma área cercada por linhas, arcos ou polilinhas e ele cria a polilinha
    fechada dela (ilhas descontadas), com área e perímetro; serve para fechar lotes desenhados com linhas soltas.
  - Simplificar (SIMPLIFICAR tolerância): tira vértices desnecessários de polilinhas (Douglas-Peucker), útil para
    linhas importadas de GIS ou GPS com milhares de pontos; a linha nova não se afasta da original mais que a tolerância.
  - Dividir área (DIVIDIRAREA m²): selecione o lote, Enter, dê a direção do corte (dois pontos) e clique do lado que
    fica com a área pedida; o lote vira dois, cortado por uma reta paralela à direção (desmembramento).
  - Rampa (RAMPA/GREIDE): clique em dois pontos com cota e veja a distância horizontal, o desnível, a distância
    inclinada e a inclinação em %, em graus e como 1:n.
  - Ponto por latitude e longitude (PONTOGEO/LATLON): digite em graus decimais (-15,7801 -47,9292) ou em graus,
    minutos e segundos com o hemisfério (15°46'48"S 47°55'45"W); o ponto entra em UTM (SIRGAS 2000) no fuso do
    desenho, ou no fuso da longitude se o desenho ainda não tem um.
  - Centroide (CENTROIDE/CENTROID): um ponto no centro de gravidade de cada contorno fechado selecionado (lote,
    gleba, círculo), com as coordenadas na linha de comando.
  - Elevação (ELEVACAO cota): dá a cota (Z) aos pontos, linhas e polilinhas selecionados, por exemplo às curvas de
    nível desenhadas à mão sobre uma imagem. O TIN (e o que sai dele: CURVAS, VOLUME, DECLIVIDADE) usa os vértices dessas
    curvas junto com os pontos.
  - Apagar repetidos (OVERKILL): objetos iguais (mesmo tipo, camada, cor e posição, a 0,1 mm, linhas também ao
    contrário) ficam uma vez só; comum em DXF e GIS importados, que trazem divisas desenhadas duas vezes.
  - Estirar (S, STRETCH): dois cantos de uma janela, ponto base e destino; os vértices e pontas dentro da janela
    andam e o resto fica (muda o tamanho do objeto), e o que está inteiro dentro anda junto, como no AutoCAD.
  - Vértices (VERTICES): cria um ponto numerado (V1, V2...) em cada vértice das linhas e polilinhas selecionadas,
    sem repetir, na camada VERTICES; com TABELAPONTOS vira a tabela de coordenadas.
  - Escala por referência (SC, depois R): diga o comprimento que existe (número ou dois pontos) e o que ele deve ter;
    o fator sai sozinho. Útil para pôr em escala uma planta escaneada ou um croqui.
  - Giro por referência (RO, depois R): diga o ângulo que existe (graus ou dois pontos) e o que ele deve ter;
    útil para deixar uma divisa na horizontal ou alinhar o desenho ao norte.
  - Cópia girada ou em escala (RO ou SC, depois C): o original fica no lugar e a cópia sai girada ou na escala
    nova (também combina com R).
  - Cópia paralela passando por um ponto (O, depois P): a distância sai do ponto clicado, como o "Through" do
    AutoCAD; coordenadas digitadas também escolhem o objeto.
  - Cópia paralela que apaga o original (O, depois A): a cópia fica no lugar do original (mesma camada e cor); a
    opção vale para os próximos O até digitar A de novo, como o OFFSETERASE do AutoCAD.
  - Alinhar (AL): selecione, Enter, e dê dois pares de pontos (origem e destino); o desenho é movido e girado para
    encaixar, e com S também escalado. Útil para levar um croqui ou planta para as coordenadas certas.
  - Copiar propriedades (MA): selecione os objetos que vão mudar, Enter, e clique no modelo; eles passam para a
    camada e a cor do modelo (e textos ficam com a mesma altura).
  - Operações com áreas: UNIAO junta contornos fechados numa área só, INTERSECAO deixa só a parte comum e SUBTRAIR tira
    de uma área os contornos escolhidos (clique na borda ou dentro); o resultado fica na camada do primeiro contorno.
  - Sobreposição (SOBREPOSICAO): selecione os lotes, Enter, clique na referência (APP, reserva legal, faixa) e Enter;
    desenha a parte de cada lote que cai dentro, informa área dentro, fora e porcentagem e monta um quadro com o total.
  - Estaqueamento (ESTACAS [intervalo]): traço e número de cada estaca do eixo (20 m por padrão), à esquerda do sentido
    do eixo, com a estaca final fracionária (ex.: 13 + 10,04), na camada ESTAQUEAMENTO.
  - Rótulo de área (RAREA): área exata (com os trechos curvos) e perímetro no meio de polilinhas fechadas e círculos,
    na camada AREAS, e a soma em m² e hectares.
  - Quadro de áreas (QAREAS [altura]): tabela ao lado do desenho com nome (o texto escrito dentro do contorno), área em m²
    e hectares e perímetro de cada contorno fechado, e o total.
  - Rótulo de coordenadas (RCO/ROTCOORD): clique no ponto e na posição; N e E sobre um patamar com linha de chamada,
    na camada COORDENADAS, com a altura de texto das cotas (DIMSCALE). Segue rotulando até o Enter.
  - Azimutes e distâncias (AZDIST altura R): em cada lado reto das linhas e polilinhas selecionadas, o azimute
    (ou o rumo, com R) em cima e a distância embaixo, paralelos ao lado e sempre legíveis.
  - Folha e carimbo (CARIMBO A0..A4 1:N): limite do papel, quadro com as margens da NBR 10068 (25 mm à esquerda)
    e carimbo de 175 × 50 mm com título, responsável técnico, data, escala e formato, a partir do canto clicado.
  - Norte (NORTE 1:N): seta do norte da quadrícula com 20 mm no papel; escala gráfica (EG/ESCALAGRAFICA 1:N):
    barra de 5 partes de valor redondo perto de 20 mm cada, com os valores em metros e a escala numérica.
  - Pontos de topografia, RTK ou estação total (IMPORTAR um .csv ou .txt): PNEZD, PENZD, NEZD ou ENZD detectados sozinhos,
    separador ; , tabulação ou espaço, vírgula ou ponto decimal; repetidos descartados; nome e descrição como atributos.
  - Memorial descritivo (MEMORIAL nome): da polilinha fechada selecionada, em sentido horário a partir do vértice
    mais ao norte, com área, perímetro, azimutes e distâncias no plano UTM SIRGAS 2000, e o quadro de vértices em CSV.
  - Superfície TIN e curvas de nível dos pontos selecionados: TIN [aresta máxima] desenha os triângulos de Delaunay
    (camada TIN); CURVAS [intervalo] [mestra a cada] [aresta máxima] (ex.: CURVAS 1 5) traça as curvas como polilinhas
    com a cota, nas camadas CURVAS e CURVAS MESTRAS.
  - Corte e aterro (VOLUME cota): volumes exatos entre a TIN dos pontos selecionados e um plano horizontal,
    com saldo e a cota de equilíbrio (corte = aterro); VOLUME sem cota usa a de equilíbrio.
  - LandXML 1.2 (.xml), o formato de troca do Civil 3D: IMPORTAR lê CgPoints e vértices de superfícies (pés viram
    metros); EXPGIS grava os pontos (selecionados ou todos) e a superfície TIN com o EPSG do fuso.
  - Exportar pontos (.csv PNEZD: ponto, norte, este, cota, descrição) em Arquivo > Exportar GIS ou com
    `--exportar pontos.csv`: os pontos selecionados ou todos, para coletora, GPS de RTK ou Civil 3D.
  - Perfil longitudinal (PERFIL exagero): selecione os pontos e o eixo (linha ou polilinha); desenha o terreno
    pela TIN com grade de cotas, estacas de 20 m e exagero vertical (padrão 10×), nas camadas PERFIL.
  - Seções transversais (SECOES meia-largura intervalo exagero): perpendiculares ao eixo a cada intervalo e no fim,
    marcadas em planta e desenhadas em quadros à direita do desenho, com a cota do eixo em cada estaca.
  - Mapa de declividade (DECLIVIDADE aresta-máxima): triângulos da TIN nas camadas das classes de relevo da Embrapa
    (0-3, 3-8, 8-20, 20-45, 45-75, 75%+), com a área de cada classe e a área acima de 45° (APP de encosta).
  - Ponto (PO/PONTO cota): pontos clicados ou digitados (x y, ou x y z com a cota), numerados P1, P2... a partir do
    maior número já usado, prontos para TIN, rótulos e tabela.
  - Rótulos de pontos (ROTULOS altura): número, cota e descrição ao lado de cada ponto selecionado, nas camadas
    PONTOS NUMERO, PONTOS COTA e PONTOS DESCRICAO (desligue uma para esconder aquele rótulo).
  - Tabela de pontos (TABELAPONTOS altura): quadro com número, E, N, cota e descrição dos pontos selecionados,
    desenhado ao lado do levantamento na camada TABELA PONTOS.
  - Grade de coordenadas (GRADE intervalo C/L): moldura arredondada ao intervalo, rótulos E e N nas bordas e
    cruzetas (C, padrão) ou linhas (L) nos cruzamentos, na camada GRADE COORDENADAS.
  - Hachura (H/HATCH): linhas paralelas recortadas pelos contornos fechados selecionados, com ilhas vazias; H ângulo espaçamento X (cruzada) ou S (simples).
  - Camadas (LA): criar, tornar atual, cor, desligar, travar, renomear (LA REN) e mover os selecionados; COR para a cor dos
    objetos novos ou dos selecionados. Nomes com acento, sem diferenciar maiúsculas. ISOLAR (LAYISO) deixa
    visíveis só as camadas dos objetos selecionados; DESISOLAR religa as que ele desligou. COPIARCAMADA nome copia os
    selecionados, no mesmo lugar, para outra camada (criada se ainda não existe). CAMADAOBJ (LAYMCUR) torna
    atual a camada do objeto clicado; DESLIGARCAMADA (LAYOFF) e TRAVARCAMADA (LAYLCK) desligam ou travam a camada
    de cada objeto clicado; LIGARCAMADAS (LAYON) e DESTRAVARCAMADAS ligam ou destravam todas de uma vez;
    SELCAMADA nome seleciona todos os objetos de uma camada para o próximo comando;
    SELTIPO tipo (LINHA, POLILINHA, CIRCULO, ARCO, TEXTO, PONTO) seleciona por tipo, ou filtra a seleção já feita;
    SELCOR n (ou SELCOR PORCAMADA) seleciona pela cor, ou filtra a seleção já feita;
    na hora de selecionar, P pega de novo os objetos do último comando de edição (como o Previous do AutoCAD),
    R passa a retirar da seleção os objetos clicados e A volta a acrescentar;
    INVERTERSELECAO (INVSEL) seleciona tudo o que não estava selecionado;
    LIMPARCAMADAS (PURGE) apaga as camadas sem nenhum objeto (menos a 0 e a atual).
  - Selecionar semelhantes (SS/SELECTSIMILAR): clique num objeto e ficam selecionados todos do mesmo tipo e da
    mesma camada (por exemplo todas as árvores), prontos para o próximo comando (apagar, mover, mudar a cor...).
  - Contar (CONTAR/COUNT): quantos objetos selecionados há em cada camada, por tipo (quantas árvores, quantos
    postes); a seleção continua valendo para o próximo comando.
  - Fechar polilinhas (FECHAR/FECHARPL): fecha as polilinhas abertas selecionadas, ligando o último vértice ao
    primeiro; se o último já estava em cima do primeiro (comum em GIS e GPS), ele vira o próprio fechamento. ABRIRPL faz o
    contrário: a polilinha deixa de ser fechada sem mudar o desenho (o fechamento vira um último vértice).
  - Alças (grips) nos objetos selecionados: esticar extremos e vértices, mudar o raio, refazer o arco pelos
    três pontos, ou mover pelo meio ou pelo centro.
  - DXF: leitura de R12 a 2018 (LINE, POINT, CIRCLE, ARC, LWPOLYLINE, POLYLINE, TEXT, MTEXT, IMAGE, camadas e
    blocos: INSERT e MINSERT explodidos com escala, giro, aninhamento e atributos; ELLIPSE e SPLINE (NURBS) como polilinhas; HATCH com contornos de polilinha, linha, arco,
    elipse e spline, o padrão como linhas recortadas (traços saem contínuos) e a sólida como contorno,
    com acentos em Windows-1252 ou \U+) e gravação em DXF 2000 (padrão, com as imagens de fundo como IMAGE
    georreferenciada, caminho relativo à pasta do DXF) ou R12; as duas auditadas sem erros pelo ezdxf.
  - Linha de comando: apelidos de mercado (L, PL, C, DI, ID, AA, E, M, CO, RO, SC, MI, O, Z, U, REDO,
    TR, EX, F, CHA, OPEN, SAVE, OSNAP, ORTHO, ?), seleção antes ou dentro do comando (clique, janela, cruzamento, T = todos), pontos absolutos, relativos (`@dx dy`) e polares por azimute ou rumo
    (`@241,67<94°16'17"`, `@50<N 30° E`), números com vírgula ou ponto.
- **Aplicativo Qt 6** (`app/`): planta com zoom no cursor e deslocamento, aderência a extremos, meios e
  centros (F3), modo ortogonal (F8), elástico dos comandos, seleção com destaque, janela azul e cruzamento
  verde, prévia dos objetos ao mover, copiar, girar, escalar e espelhar, Delete apaga e Ctrl+A seleciona tudo,
  histórico e linha de comando, abrir e salvar DXF, e exportar a folha em PDF, SVG ou PNG (Ctrl+P ou
  EXPORTAR): folhas A4 a A0 (NBR 10068), orientação automática, escala ajustada ou 1:N, desenho inteiro
  ou a vista da tela, cores ACI com a cor 7 em preto no papel.
- **Faixa de abas** no alto da janela, com ícones próprios do ALVS CAD: aba Início (Desenhar, Modificar,
  Anotação, Camadas, Utilitários), Terreno (pontos, TIN, curvas, perfil), Lotes e Áreas (quadro de áreas,
  memorial, azimutes e distâncias, sobreposição) e Folha (carimbo, norte, escala gráfica, grade, exportar). Cada botão digita um comando que já existe (o clique cancela o
  comando em curso); a tabela de botões fica no núcleo (`comandos/faixa.hpp`) e um teste confere que todo botão
  chama um comando conhecido.
- **Barra de estado com botões** de Aderência e Ortogonal (os mesmos de F3 e F8) e **sugestões ao digitar**:
  a linha de comando lista os nomes e apelidos que começam com o que foi digitado.
- **Paleta de Camadas** (Exibir > Camadas): lista com camada atual, cor, ligar e desligar, travar e número de
  objetos; botões Nova, Tornar atual e Mover selecionados, e duplo clique na cor para trocar. Cada mudança vira
  um comando LA, como se fosse digitado.
- **Paleta de Propriedades** (abaixo da de Camadas): tipo, camada, cor e medidas do que está selecionado
  (comprimento, área, vértices, centro e raio, coordenadas, atributos GIS); trocar a camada ou a cor vira LA PARA
  ou COR. Sem seleção, mostra a camada e a cor dos objetos novos.
- **Paredes** (PAREDE espessura, aba Edificação): linhas e polilinhas selecionadas viram o contorno da parede
  em volta do eixo, com cantos em meia-esquadria (eixo fechado dá a face externa e a interna), na camada PAREDES;
  o eixo fica.
- **Portas e janelas** (PORTA largura, padrão 0,80; JANELA largura, padrão 1,20): clique no eixo da parede e o
  eixo ganha o vão; a porta desenha a folha a 90° e o giro (camada PORTAS) e a janela, três linhas na espessura
  da parede (camada JANELAS). Feito antes da PAREDE, as paredes já saem com os vãos.
- **Cômodos** (COMODO nome, aba Edificação): clique dentro do cômodo e o nome e a área (A = 12,00 m²) são
  escritos no ponto, na camada COMODOS; a área é a da região fechada pelas paredes em volta do clique.
- **Modelo 3D** (Arquivo > Exportar modelo 3D, ou `--exportar x.obj`): as paredes da camada PAREDES
  são levantadas com pé-direito de 2,80 m e, com lajes e telhados, gravadas em OBJ (abre no SketchUp, Blender e similares).
- **Vista 3D** (VISTA3D ou 3D, aba Edificação): janela que mostra as paredes em 3D, sombreadas; arraste para
  girar, use a roda para aproximar e o duplo clique para voltar à vista de sudoeste. Atualiza sozinha ao editar.
- **Lajes e telhados** (LAJE espessura e TELHADO inclinação em %, aba Edificação): selecione contornos fechados;
  a laje fica sobre as paredes e o telhado sobre a laje, de quatro águas nos retângulos (cumeeira no lado maior)
  e em pirâmide nos outros polígonos. Aparecem na VISTA3D e no OBJ.
- **Pavimentos** (PAVIMENTO n): PAREDE, LAJE e TELHADO passam a trabalhar no andar n (1 = térreo). Cada andar
  começa no topo da laje do de baixo, na VISTA3D e no OBJ.
- **Imagens de fundo** (comando IMAGEM): TIFF, GeoTIFF e BigTIFF, PNG e JPG, georreferenciadas pelas tags GeoTIFF
  (lidas pelo núcleo, sem biblioteca externa: escala e amarração, matriz com giro, PixelIsPoint, EPSG) ou
  pelo arquivo de mundo (.tfw, .jgw, .pgw, .wld). Pirâmide de resoluções para navegar rápido; entram
  também no PDF e no PNG exportados.
- **Importar GIS** (comando IMPORTAR): Shapefile (.shp com .dbf, .prj e .cpg; pontos, linhas e polígonos
  com buracos, com Z), GeoJSON (RFC 7946, todos os tipos de geometria) e KML (Placemark, MultiGeometry,
  ExtendedData). Latitude e longitude viram UTM SIRGAS 2000 no fuso dos dados (ou no fuso do desenho);
  cada arquivo vira uma camada e cada objeto guarda os atributos da feição, que o comando LI mostra.
- **Exportar GIS** (comando EXPGIS): Shapefile (um conjunto por tipo de geometria, com .prj do SIRGAS 2000
  UTM e atributos em UTF-8), GeoJSON e KML (em longitude e latitude), dos selecionados ou de tudo.
  O comando FUSO define o fuso UTM do desenho (ex.: FUSO 23S). KMZ também é lido, com o próprio
  descompactador ZIP/DEFLATE do núcleo.
- **GeoPackage (.gpkg)**, o formato padrão do QGIS: lê todas as tabelas de feições (cada uma vira uma camada,
  com o sistema de coordenadas de cada tabela) e grava uma tabela por camada em SIRGAS 2000 / UTM com o EPSG
  do fuso. Conferido com o GDAL nos dois sentidos. Usa o SQLite embutido (domínio público).
- **Projeto ALVS (.alvs)**: guarda tudo o que o DXF R12 perde (atributos GIS, imagens de fundo com a
  georreferência, fuso UTM), em texto legível, com números gravados sem perda e gravação atômica
  (Salvar = Ctrl+S, Salvar como = Ctrl+Shift+S).

- **Modo de aprendizado** (F1 ou APRENDER): 8 lições com teoria e prática, conferidas no próprio desenho
  (o passo avança sozinho quando a tarefa está feita): linha de comando e coordenadas, mediatriz e bissetriz
  com régua e compasso, concordância, azimute e rumo, UTM e fuso, escala e folhas da NBR 10068, e o ponto na
  épura de Monge.

## Desempenho medido (Portão 1)

`alvs_bench 1000000` gera um desenho de 1 milhão de entidades, grava e lê o DXF (187 MB):

| Etapa | Tempo (Linux, 1 núcleo) |
| --- | --- |
| Leitura do DXF | 0,85 s (meta: menos de 10 s) |
| Gravação DXF R12 | 2,9 s |
| Extensão do desenho | 0,02 s |
| Índice espacial (construção) | 0,74 s |
| Consulta de uma região de 2 × 2 m | 3,7 µs |

O desenho na tela ainda usa QPainter (CPU). O renderizador em GPU (QRhi: Vulkan, Metal, Direct3D 12)
é o próximo passo da fase 1, para navegar a 60 quadros por segundo com esse volume.

## Compilar

Requisitos: CMake 3.21+, compilador C++20 (MSVC 2022, Apple Clang 15+, GCC 12+) e Qt 6.4+ para o aplicativo.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/ferramentas/alvs_bench 1000000
```

Sem Qt, o núcleo, os testes e a ferramenta de desempenho compilam normalmente (`-DALVS_APP=OFF`).

O aplicativo aceita, para testes automáticos:
`"ALVS CAD" desenho.dxf --executar "L|0 0|@100<45|" --captura tela.png`, e também
`--importar dados.shp`, `--imagem foto.tif`, `--salvar projeto.alvs` e `--exportar folha.pdf` (também .svg, .png,
.dxf, .alvs e os formatos GIS; outra extensão dá erro).

A integração contínua (GitHub Actions) compila e testa em Windows, macOS e Linux a cada envio e publica
o pacote do Windows (.zip) e do macOS (.dmg, ainda sem assinatura) como artefatos.

## Estrutura

| Pasta | Conteúdo |
| --- | --- |
| `core/include/alvs/geometria` | Geometria analítica e polígonos |
| `core/include/alvs/geodesia` | UTM / SIRGAS 2000 |
| `core/include/alvs/comandos` | Entrada de comandos e pontos; sessão da linha de comando |
| `core/include/alvs/documento` | Entidades, camadas, transações |
| `core/include/alvs/arquivos` | DXF, projeto .alvs, folhas e SVG |
| `core/include/alvs/levantamento` | Pontos de topografia e memorial descritivo |
| `core/include/alvs/superficie` | TIN (Delaunay) e curvas de nível |
| `core/include/alvs/gis` | Importar e exportar Shapefile, GeoPackage, GeoJSON, KML e KMZ |
| `third_party/sqlite` | SQLite (domínio público), base do GeoPackage |
| `core/include/alvs/compressao` | ZIP e DEFLATE |
| `core/include/alvs/raster` | Cabeçalho GeoTIFF e arquivo de mundo |
| `app/` | Aplicativo Qt 6 |
| `tests/` | Testes do núcleo (sem dependências) e arquivos de exemplo |
| `ferramentas/` | Medição de desempenho |
| `docs/` | Licenças de terceiros |

## Próximos passos da fase 1

1. Renderizador em GPU sobre QRhi.
2. Mais edição: concordar e chanfrar com arcos e entre linha e polilinha; cotas e hachuras associativas; blocos como objetos (hoje são explodidos ao abrir).
3. Formatos: ECW e mapas online; DWG pelo ODA (ver o plano).
4. Instaladores assinados: MSIX no Windows, .dmg notarizado no macOS.
5. Empacotar o ALVS Infra 0.3 como instalável para uso imediato enquanto o núcleo cresce.
