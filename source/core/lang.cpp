#include "lang.hpp"
#include <cstring>

Lang lang = FR;

// Même nombre de {} et même ordre dans chaque langue : vérifié par tests/lang.py.
static const char* const TABLE[][3] = {
    {"o", "B", "B"}, {"Ko", "KB", "KB"}, {"Mo", "MB", "MB"}, {"Go", "GB", "GB"}, {"To", "TB", "TB"},
    {" %", "%", " %"},
    {"« {} »", "“{}”", "«{}»"},
    {"{} : {}", "{}: {}", "{}: {}"},
    // Avertissements
    {"Ce dossier contient vos jeux installés : ils ne démarreront plus.", "This folder holds your installed games: they will no longer start.", "Esta carpeta contiene tus juegos instalados: dejarán de funcionar."},
    {"Ce dossier contient l'emuMMC : elle ne démarrera plus.", "This folder holds the emuMMC: it will no longer boot.", "Esta carpeta contiene la emuMMC: dejará de arrancar."},
    {"Élément du système (CFW) : la console pourrait ne plus démarrer dessus.", "System item (CFW): the console may no longer boot into it.", "Elemento del sistema (CFW): la consola podría dejar de arrancar con él."},
    {"Ce dossier contient tous vos homebrews.", "This folder holds all your homebrew.", "Esta carpeta contiene todos tus homebrews."},
    {"Il ne restera aucun exemplaire de {}.", "No copy of {} will be left.", "No quedará ninguna copia de {}."},
    {"{} seront libérés. Il n'y a pas de corbeille.", "{} will be freed. There is no recycle bin.", "Se liberarán {}. No hay papelera."},
    {"Il n'y a pas de corbeille.", "There is no recycle bin.", "No hay papelera."},
    {"Supprimer {} ?", "Delete {}?", "¿Eliminar {}?"},
    {"Déplacer {} ?", "Move {}?", "¿Mover {}?"},
    {"Renommer {} ?", "Rename {}?", "¿Cambiar el nombre de {}?"},
    // Aperçu
    {"{} n'existe plus.", "{} no longer exists.", "{} ya no existe."},
    {"Ce fichier est vide.", "This file is empty.", "Este archivo está vacío."},
    {"Ce fichier ne peut pas être lu.", "This file can't be read.", "No se puede leer este archivo."},
    {"Cette image est trop lourde pour l'aperçu.", "This image is too large to preview.", "Esta imagen es demasiado grande para la vista previa."},
    {"Cette image ne peut pas être affichée.", "This image can't be displayed.", "No se puede mostrar esta imagen."},
    {"Pas d'aperçu pour ce type de fichier.", "No preview for this type of file.", "No hay vista previa para este tipo de archivo."},
    {"[Seul le début est affiché. Taille du fichier : {}]", "[Only the beginning is shown. File size: {}]", "[Solo se muestra el principio. Tamaño del archivo: {}]"},
    {"{} / {} lignes", "{} / {} lines", "{} / {} líneas"},
    // Opérations
    {"Préparation…", "Preparing…", "Preparando…"},
    {"Dossier {} créé.", "Folder {} created.", "Carpeta {} creada."},
    {"{} ne peut pas aller dans lui-même.", "{} can't go inside itself.", "{} no puede ir dentro de sí misma."},
    {"Opération annulée.", "Operation cancelled.", "Operación cancelada."},
    {"Place insuffisante : il faut {}, il reste {}.", "Not enough space: {} needed, {} left.", "Espacio insuficiente: se necesitan {} y quedan {}."},
    {"Déjà dans ce dossier.", "Already in this folder.", "Ya está en esta carpeta."},
    {"Renommé en {}.", "Renamed to {}.", "Nuevo nombre: {}."},
    {"{} élément supprimé.", "{} item deleted.", "{} elemento eliminado."}, {"{} éléments supprimés.", "{} items deleted.", "{} elementos eliminados."},
    {"{} élément copié.", "{} item copied.", "{} elemento copiado."}, {"{} éléments copiés.", "{} items copied.", "{} elementos copiados."},
    {"{} élément déplacé.", "{} item moved.", "{} elemento movido."}, {"{} éléments déplacés.", "{} items moved.", "{} elementos movidos."},
    {"{} élément à déplacer. Allez dans le dossier voulu, puis X et Coller ici.", "{} item to move. Go to the target folder, then X and Paste here.", "{} elemento para mover. Ve a la carpeta de destino, pulsa X y Pegar aquí."},
    {"{} éléments à déplacer. Allez dans le dossier voulu, puis X et Coller ici.", "{} items to move. Go to the target folder, then X and Paste here.", "{} elementos para mover. Ve a la carpeta de destino, pulsa X y Pegar aquí."},
    {"{} élément à copier. Allez dans le dossier voulu, puis X et Coller ici.", "{} item to copy. Go to the target folder, then X and Paste here.", "{} elemento para copiar. Ve a la carpeta de destino, pulsa X y Pegar aquí."},
    {"{} éléments à copier. Allez dans le dossier voulu, puis X et Coller ici.", "{} items to copy. Go to the target folder, then X and Paste here.", "{} elementos para copiar. Ve a la carpeta de destino, pulsa X y Pegar aquí."},
    {"Vérifiez la sélection, puis X et Supprimer.", "Check the selection, then X and Delete.", "Revisa la selección, pulsa X y Eliminar."},
    {"carte pleine", "card full", "tarjeta llena"},
    {"chemin trop long", "path too long", "ruta demasiado larga"},
    {"existe déjà", "already exists", "ya existe"},
    {"erreur de lecture ou d'écriture de la carte", "card read or write error", "error de lectura o escritura de la tarjeta"},
    {"Lecture impossible de {}", "Can't read {}", "No se puede leer {}"},
    {"Création impossible de {}", "Can't create {}", "No se puede crear {}"},
    {"Écriture impossible de {}", "Can't write {}", "No se puede escribir {}"},
    {"Suppression impossible de {}", "Can't delete {}", "No se puede eliminar {}"},
    {"Déplacement impossible de {}", "Can't move {}", "No se puede mover {}"},
    {"Impossible de renommer {}", "Can't rename {}", "No se puede cambiar el nombre de {}"},
    {"Introuvable : {}", "Not found: {}", "No encontrado: {}"},
    {"Copie incomplète de {}.", "Incomplete copy of {}.", "Copia incompleta de {}."},
    {"Lecture impossible du dossier {}.", "Can't read the folder {}.", "No se puede leer la carpeta {}."},
    {"La racine de la carte ne peut pas être supprimée.", "The root of the card can't be deleted.", "No se puede eliminar la raíz de la tarjeta."},
    {"{} existe déjà.", "{} already exists.", "{} ya existe."},
    {"Il faut donner un nom.", "Please enter a name.", "Escribe un nombre."},
    {"Un nom ne peut pas contenir / \\ : * ? \" < > |", "A name can't contain / \\ : * ? \" < > |", "Un nombre no puede contener / \\ : * ? \" < > |"},
    {"Ce nom contient un caractère interdit.", "This name contains a forbidden character.", "Este nombre contiene un carácter no permitido."},
    {"Pas d'accents ni de caractères spéciaux : la console ne montrerait plus ce fichier.", "No accents or special characters: the console would no longer show this file.", "Sin acentos ni caracteres especiales: la consola dejaría de mostrar este archivo."},
    {"{} contient des fichiers que la console ne montre pas (accents). Utilisez un ordinateur.", "{} contains files that the console doesn't show (accents). Use a computer.", "{} contiene archivos que la consola no muestra (acentos). Usa un ordenador."},
    {"Un nom ne peut pas finir par un espace ou un point.", "A name can't end with a space or a period.", "Un nombre no puede acabar en espacio ni en punto."},
    {"Ce nom est trop long.", "This name is too long.", "Este nombre es demasiado largo."},
    {"Nouveau nom", "New name", "Nuevo nombre"},
    {"Nom du dossier", "Folder name", "Nombre de la carpeta"},
    {"Nom ou partie du nom à chercher", "Name or part of the name to find", "Nombre o parte del nombre que buscar"},
    // Menus et boutons
    {"Copier", "Copy", "Copiar"}, {"Déplacer", "Move", "Mover"}, {"Coller ici", "Paste here", "Pegar aquí"}, {"Coller ici ({})", "Paste here ({})", "Pegar aquí ({})"},
    {"Renommer", "Rename", "Cambiar nombre"}, {"Nouveau dossier", "New folder", "Nueva carpeta"}, {"Supprimer", "Delete", "Eliminar"},
    {"Tout sélectionner", "Select all", "Seleccionar todo"}, {"Tout désélectionner", "Deselect all", "Deseleccionar todo"},
    {"Sélectionner tous les fichiers", "Select all files", "Seleccionar todos los archivos"},
    {"Garder un seul exemplaire", "Keep only one copy", "Conservar una sola copia"},
    {"Voir dans les fichiers", "Show in files", "Ver en archivos"},
    {"Ouvrir", "Open", "Abrir"}, {"Retour", "Back", "Volver"}, {"Actions", "Actions", "Acciones"}, {"Actions, coller", "Actions, paste", "Acciones, pegar"},
    {"Sélectionner", "Select", "Seleccionar"}, {"Trier, filtrer", "Sort, filter", "Ordenar, filtrar"}, {"Trier", "Sort", "Ordenar"}, {"Filtrer", "Filter", "Filtrar"},
    {"Lancer", "Start", "Iniciar"}, {"Quitter", "Quit", "Salir"}, {"Menu", "Menu", "Menú"}, {"Choisir", "Choose", "Elegir"}, {"Fermer", "Close", "Cerrar"},
    {"Annuler", "Cancel", "Cancelar"}, {"Annulation…", "Cancelling…", "Cancelando…"},
    {"Afficher", "Show", "Mostrar"}, {"Trier par", "Sort by", "Ordenar por"},
    {"Taille, du plus gros au plus petit", "Size, largest to smallest", "Tamaño, de mayor a menor"}, {"Nom, de A à Z", "Name, A to Z", "Nombre, de la A a la Z"},
    {"Tous les fichiers", "All files", "Todos los archivos"}, {"Images", "Images", "Imágenes"}, {"Vidéos et musique", "Videos and music", "Vídeos y música"},
    {"Archives", "Archives", "Comprimidos"}, {"Jeux et homebrews", "Games and homebrew", "Juegos y homebrews"}, {"Textes", "Text files", "Textos"},
    // Écrans
    {"Fichiers", "Files", "Archivos"}, {"Jeux", "Games", "Juegos"}, {"Homebrews", "Homebrew", "Homebrews"}, {"Outils", "Tools", "Herramientas"},
    {"{} libres sur {}", "{} free of {}", "{} libres de {}"},
    {"Carte SD", "SD card", "Tarjeta SD"},
    {"{} élément", "{} item", "{} elemento"}, {"{} éléments", "{} items", "{} elementos"},
    {"Calcul…", "Measuring…", "Calculando…"}, {"utilisés", "used", "usados"},
    {"Jeu", "Game", "Juego"}, {"Mises à jour", "Updates", "Actualizaciones"}, {"Sur la console", "On console", "En la consola"}, {"sur la console", "on console", "en la consola"},
    {"Homebrew", "Homebrew", "Homebrew"}, {"Sélection", "Selection", "Selección"}, {"Dossier", "Folder", "Carpeta"}, {"Fichier", "File", "Archivo"},
    {"Type", "Type", "Tipo"}, {"Libre", "Free", "Libre"}, {"Carte utilisée", "Card used", "Tarjeta usada"},
    {"{} jeu", "{} game", "{} juego"}, {"{} jeux", "{} games", "{} juegos"}, {"{} homebrew", "{} homebrew", "{} homebrew"}, {"{} homebrews", "{} homebrews", "{} homebrews"},
    {"{}, de A à Z", "{}, A to Z", "{}, de la A a la Z"}, {"{}, du plus gros au plus petit", "{}, largest to smallest", "{}, de mayor a menor"},
    {"{} résultat", "{} result", "{} resultado"}, {"{} résultats", "{} results", "{} resultados"}, {"{} pour {}", "{} for {}", "{} para {}"},
    {"Les {} plus gros fichiers, hors jeux installés et emuMMC", "The {} largest files, except installed games and emuMMC", "Los {} archivos más grandes, sin juegos instalados ni emuMMC"},
    {"Le plus gros fichier", "The largest file", "El archivo más grande"},
    {"{} élément à nettoyer", "{} item to clean up", "{} elemento para limpiar"}, {"{} éléments à nettoyer", "{} items to clean up", "{} elementos para limpiar"},
    {"Fichiers identiques", "Identical files", "Archivos idénticos"}, {"{} en tout", "{} in total", "{} en total"}, {"{} à récupérer", "{} to recover", "{} por recuperar"},
    {"Lecture des jeux…", "Reading games…", "Leyendo los juegos…"},
    {"Calcul des tailles : {} fichier", "Measuring sizes: {} file", "Calculando tamaños: {} archivo"}, {"Calcul des tailles : {} fichiers", "Measuring sizes: {} files", "Calculando tamaños: {} archivos"},
    {"Trié par nom", "Sorted by name", "Ordenado por nombre"}, {"Trié par taille", "Sorted by size", "Ordenado por tamaño"},
    {"{}, par nom", "{}, by name", "{}, por nombre"}, {"{}, par taille", "{}, by size", "{}, por tamaño"},
    {"Aucun fichier de ce type dans ce dossier.", "No files of this type in this folder.", "No hay archivos de este tipo en esta carpeta."},
    {"Ce dossier est vide.", "This folder is empty.", "Esta carpeta está vacía."}, {"Ce dossier ne peut pas être lu.", "This folder can't be read.", "No se puede leer esta carpeta."},
    {"Aucun fichier de ce type dans les résultats.", "No files of this type in the results.", "No hay archivos de este tipo en los resultados."},
    {"Aucun homebrew dans le dossier switch.", "No homebrew in the switch folder.", "No hay homebrews en la carpeta switch."}, {"Aucun jeu installé.", "No games installed.", "No hay juegos instalados."},
    {"Dossier vide", "Empty folder", "Carpeta vacía"},
    {"La liste des jeux n'est pas accessible.", "The list of games isn't available.", "No se puede acceder a la lista de juegos."}, {"La liste des jeux n'a pas pu être lue.", "The list of games couldn't be read.", "No se ha podido leer la lista de juegos."},
    {"Titre {}", "Title {}", "Título {}"},
    {"Actualiser les tailles", "Refresh sizes", "Actualizar tamaños"}, {"Tailles actualisées.", "Sizes refreshed.", "Tamaños actualizados."},
    {"La carte a changé. Pour recalculer : X, Actualiser les tailles.", "The card has changed. To recalculate: X, Refresh sizes.", "La tarjeta ha cambiado. Para recalcular: X, Actualizar tamaños."},
    // Contenu d'un jeu
    {"Mise à jour v{}", "Update v{}", "Actualización v{}"}, {"Mise à jour du DLC {}", "Update for DLC {}", "Actualización del DLC {}"}, {"MAJ", "UPD", "ACT"},
    {"Mises à jour et DLC", "Updates and DLC", "Actualizaciones y DLC"}, {"Mémoire de la console", "Console memory", "Memoria de la consola"},
    {"Lecture du jeu…", "Reading game…", "Leyendo el juego…"}, {"Aucune mise à jour ni DLC installé.", "No update or DLC installed.", "No hay actualizaciones ni DLC instalados."},
    {"Ce contenu disparaîtra du jeu. Il faudra le réinstaller pour le retrouver.", "This content will leave the game. You will need to install it again to get it back.", "Este contenido desaparecerá del juego. Tendrás que instalarlo de nuevo para recuperarlo."},
    {"Retour à la version d'origine. Des sauvegardes récentes pourraient ne plus s'ouvrir.", "Back to the original version. Recent save data may no longer load.", "Volverás a la versión original. Las partidas recientes podrían no cargarse."},
    {"Suppression terminée.", "Deleted.", "Eliminado."}, {"Le contenu de ce jeu n'a pas pu être lu.", "The content of this game couldn't be read.", "No se ha podido leer el contenido de este juego."},
    {"Suppression impossible. Rien n'a été modifié.", "Couldn't delete. Nothing was changed.", "No se ha podido eliminar. No se ha modificado nada."},
    {"Fermez d'abord ce jeu. S'il sert à lancer StorageNX, passez par un autre jeu.", "Close this game first. If it is used to start StorageNX, use another game.", "Cierra antes este juego. Si lo usas para abrir StorageNX, usa otro juego."},
    {"Supprimé du jeu, mais une partie de la place n'a pas été libérée.", "Removed from the game, but some space was not freed.", "Eliminado del juego, pero no se ha liberado todo el espacio."},
    {"Suppression interrompue. Redémarrez la console : ce jeu sera peut-être à réinstaller.", "Deletion interrupted. Restart the console: you may need to reinstall this game.", "Eliminación interrumpida. Reinicia la consola: quizá debas reinstalar este juego."},
    {"{} avec les mises à jour et les DLC. Les sauvegardes sont conservées.", "{} including updates and DLC. Save data is kept.", "{} con las actualizaciones y los DLC. Las partidas guardadas se conservan."},
    {"{} en tout. Il faudra réinstaller ces contenus pour les retrouver.", "{} in total. You will need to install this content again to get it back.", "{} en total. Tendrás que instalar de nuevo este contenido para recuperarlo."},
    {"La console a refusé de supprimer ce jeu.", "The console refused to delete this game.", "La consola no ha permitido eliminar este juego."},
    {"StorageNX, que vous utilisez en ce moment, sera supprimé.", "StorageNX, which you are using right now, will be deleted.", "StorageNX, que estás usando ahora mismo, se eliminará."},
    // Outils
    {"Retrouver un fichier ou gagner de la place", "Find a file or free up space", "Encontrar un archivo o liberar espacio"},
    {"Rechercher", "Search", "Buscar"}, {"Trouver un fichier ou un dossier par son nom, sur toute la carte.", "Find a file or folder by name, anywhere on the card.", "Encuentra un archivo o una carpeta por su nombre en toda la tarjeta."},
    {"Plus gros fichiers", "Largest files", "Archivos más grandes"}, {"Les 100 fichiers les plus lourds, quel que soit leur dossier.", "The 100 largest files, whatever folder they are in.", "Los 100 archivos que más ocupan, en cualquier carpeta."},
    {"Nettoyer", "Clean up", "Limpiar"}, {"Fichiers cachés de Mac et Windows, dossiers vides, rapports de crash.", "Hidden Mac and Windows files, empty folders, crash reports.", "Archivos ocultos de Mac y Windows, carpetas vacías, informes de errores."},
    {"Trouver les doublons", "Find duplicates", "Buscar duplicados"}, {"Fichiers au contenu identique, à partir de 1 Mo. Peut durer plusieurs minutes.", "Files with identical content, from 1 MB. May take several minutes.", "Archivos con el mismo contenido, desde 1 MB. Puede tardar varios minutos."},
    {"Fichiers corrompus", "Corrupted files", "Archivos dañados"}, {"Lit chaque fichier pour trouver ceux qui sont abîmés. Peut durer longtemps.", "Reads every file to find damaged ones. May take a long time.", "Lee cada archivo para encontrar los dañados. Puede tardar mucho."},
    {"{} fichier corrompu", "{} corrupted file", "{} archivo dañado"}, {"{} fichiers corrompus", "{} corrupted files", "{} archivos dañados"}, {"Aucun fichier corrompu.", "No corrupted files.", "No hay archivos dañados."},
    {"Fichier illisible", "Unreadable file", "Archivo ilegible"}, {"Dossier illisible", "Unreadable folder", "Carpeta ilegible"}, {"Fichier incomplet", "Incomplete file", "Archivo incompleto"},
    {"Contenu abîmé", "Damaged content", "Contenido dañado"}, {"Fichier vide", "Empty file", "Archivo vacío"}, {"Contenu effacé", "Blank content", "Contenido en blanco"},
    {"vérification des fichiers", "checking files", "comprobando archivos"}, {"Vérification arrêtée : liste incomplète.", "Check stopped: the list is incomplete.", "Comprobación detenida: la lista está incompleta."},
    {"Aucun nom ne contient {}.", "No name contains {}.", "Ningún nombre contiene {}."}, {"Aucun fichier à lister.", "No files to list.", "No hay archivos que mostrar."},
    {"Rien à nettoyer.", "Nothing to clean up.", "No hay nada que limpiar."}, {"Aucun doublon.", "No duplicates.", "No hay duplicados."},
    {"{} exemplaire", "{} copy", "{} copia"}, {"{} exemplaires", "{} copies", "{} copias"}, {"{} dans {}", "{} in {}", "{} en {}"},
    {"Fichier caché de Mac", "Hidden Mac file", "Archivo oculto de Mac"}, {"Fichier caché de Windows", "Hidden Windows file", "Archivo oculto de Windows"}, {"Dossier caché de Mac", "Hidden Mac folder", "Carpeta oculta de Mac"},
    {"Rapports de crash", "Crash reports", "Informes de errores"}, {"Corbeille du Mac", "Mac Trash", "Papelera de Mac"}, {"Recherche annulée.", "Search cancelled.", "Búsqueda cancelada."},
    {"comparaison des fichiers", "comparing files", "comparando archivos"}, {"lecture de la carte", "reading the card", "leyendo la tarjeta"}, {"Lecture de la carte", "Reading the card", "Leyendo la tarjeta"},
    {"Étape {} sur {} : {}", "Step {} of {}: {}", "Paso {} de {}: {}"},
    {"Suppression…", "Deleting…", "Eliminando…"}, {"Copie…", "Copying…", "Copiando…"}, {"Déplacement…", "Moving…", "Moviendo…"}, {"Changement de nom…", "Renaming…", "Cambiando el nombre…"},
    {"Création du dossier…", "Creating folder…", "Creando la carpeta…"}, {"Ouverture…", "Opening…", "Abriendo…"}, {"Recherche…", "Searching…", "Buscando…"},
    {"{} sur {}", "{} of {}", "{} de {}"}, {"{} élément parcouru", "{} item checked", "{} elemento revisado"}, {"{} éléments parcourus", "{} items checked", "{} elementos revisados"},
};

const char* tr(const char* fr) {
    if (lang != FR) for (auto& t : TABLE) if (!strcmp(t[0], fr)) return t[lang];
    return fr;
}
std::string trf(const char* fr, std::initializer_list<std::string> args) {
    std::string s = tr(fr);
    size_t at = 0;
    for (auto& a : args) {
        if ((at = s.find("{}", at)) == std::string::npos) break;
        s.replace(at, 2, a);
        at += a.size(); // un nom de fichier peut lui-même contenir {}
    }
    return s;
}
std::string trn(size_t n, const char* one, const char* many) {
    return trf(n == 1 || (!n && lang == FR) ? one : many, {std::to_string(n)});
}
std::string quoted(const std::string& name) { return trf("« {} »", {name}); }
