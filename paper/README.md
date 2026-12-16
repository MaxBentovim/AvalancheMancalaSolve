# The paper

* `Solving-Avalanche-Mancala.pdf`: the paper.
* `avalanche.tex`: its LaTeX source, in the Springer LNCS format, with `references.bib` (BibTeX, style
  `splncs04`) and `avalanche.bbl`, the compiled bibliography.
* `tab_grid.tex` and `tab_variants.tex`: the bodies of Tables 1 and 2. From the repository's root,
  `python3 scripts/make_tables.py results paper` writes them from the raw outputs.
* `figure2.pdf`: Fig. 2. From the repository's root,
  `python3 scripts/make_figure.py results/pie_p6.txt paper/figure2.pdf` draws it (needs matplotlib).

To build the PDF you need `llncs.cls` and `splncs04.bst`, which Springer distributes and TeX Live
includes in its texlive-publishers collection:

```sh
cd paper
pdflatex avalanche && bibtex avalanche && pdflatex avalanche && pdflatex avalanche
```

This writes `avalanche.pdf`; the copy in this folder is that file under the paper's title.
