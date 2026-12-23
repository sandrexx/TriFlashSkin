# TriFlash Skin: face = schermata principale (skin), menu = menu a icone e Setup (app)
PKG          := triflash
COMPS        := face menu
ASSETS       := assets.json
face_KIND    := skin
face_SRCS    := face.c
menu_KIND    := app
menu_SRCS    := menu.c
menu_RAM_TOP := 1
include ../../CECDockSDK/sdk/dock.mk
