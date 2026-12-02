# Why?
This is a toy program and highly inspired by [sioyek](https://github.com/ahrm/sioyek), now its features is a only a subset of what features sioyek has. I build this simply because building something with raylib is quite fun and sioyek is a pain in the ass to build on my system(fedora).

This project only depends on raylib and mupdf currently.

Since this is my first project, I don't really know how to build a config system so the keybinding is hardcoded in the code. The keybindings are following:

| Keybindings | Functions                                       |
| ----------- | ----------------------------------------------- |
| \<page\>g   | go to \<page\>, for example 34g goes to page 34 |
| gg          | go to the top                                   |
| G(shift+g)  | go to the bottom                                |
| j           | go down 60 pixels                               |
| k           | go up 60 pixels                                 |
| l           | go right 60 pixels                              |
| h           | go left 60 pixels                               |
| m\<mark\>   | mark current mark with \<mark\>                 |
| gm\<mark\>  | goto the page marked with \<mark\>              |
| t           | open the table of content                       |
| CTRL+n      | go to the next table of content entry           |
| CTRL+p      | go to the previous table of content entry       |
| CTRL+m      | goto the page matched with the toc entry        |
| q           | quit the pdf viewer                             |


Currently, valid mark contains only \[a-z0-9\], 36 characters in total.

# TODO
- [X] If no table of content, the program will crash
- [X] Implement the matching with fuzzy_match in toc
- [ ] Use better configuration
- [ ] Add current zoom factor to mark structure
- [ ] Implement a zoom_viewer that can zoom with a zoom factor as input
- [ ] Enable mouse to scroll
- [ ] Enable search pattern in document
