# A game's player as a WebAssembly module for the page (web/index.html): NAME.js and NAME.wasm,
# createGame(). The page starts it, once it has the player's ROM.
function(web_player TARGET NAME)
    set_target_properties(${TARGET} PROPERTIES OUTPUT_NAME ${NAME})
    target_link_options(${TARGET} PRIVATE -sMODULARIZE -sEXPORT_NAME=createGame -sENVIRONMENT=web
        -sINVOKE_RUN=0 -sEXIT_RUNTIME -sFORCE_FILESYSTEM -lidbfs.js
        -sEXPORTED_RUNTIME_METHODS=callMain,FS,IDBFS -sINCOMING_MODULE_JS_API=canvas,print,printErr,onExit,onAbort)
endfunction()
