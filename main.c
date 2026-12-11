/* Personal Expense & Budget Tracker - Free Software under GPLv3
 * Author: Amine Hamitouche
 */

#if !defined(_WIN32)
#define _POSIX_C_SOURCE 199309L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <time.h>

#if defined(_WIN32)
#include <io.h>
#include <windows.h>
#define isatty _isatty
#define fileno _fileno
static void enable_utf8_console(void) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
}
static void sleep_ms(int ms) {
    if (ms > 0) {
        Sleep((DWORD)ms);
    }
}
static int get_term_width(void) {
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h != INVALID_HANDLE_VALUE && GetConsoleScreenBufferInfo(h, &csbi)) {
        int w = (int)(csbi.srWindow.Right - csbi.srWindow.Left + 1);
        if (w >= 40) {
            return w;
        }
    }
    return 80;
}
#else
#include <unistd.h>
#include <sys/ioctl.h>
static void enable_utf8_console(void) {}
static void sleep_ms(int ms) {
    if (ms <= 0) {
        return;
    }
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}
static int get_term_width(void) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col >= 40) {
        return (int)ws.ws_col;
    }
    return 80;
}
#endif

#define FILE_NAME "expenses.csv"
#define TEMP_FILE "expenses.tmp"
#define BALANCE_FILE "balance.txt"
#define CURRENCY_FILE "currency.txt"
#define LANG_FILE "language.txt"
#define REPORT_FILE "report_summary.txt"
#define MAX_DESC 100
#define MAX_MARK 60
#define MAX_DATE 16
#define MAX_CURR 32
#define MAX_LANG 48
#define MAX_LINE 512

/* Low-glare, eye-comfort ANSI color and style codes */
#define RST     "\033[0m"
#define BOLD    "\033[1m"
#define DIM     "\033[2m"
#define RED     "\033[31m"
#define GRN     "\033[32m"
#define YEL     "\033[33m"
#define BLU     "\033[34m"
#define MAG     "\033[35m"
#define CYN     "\033[36m"
#define WHT     "\033[37m"
#define BG_BLK  "\033[40m"
#define CLR_SCR "\033[2J\033[H"

typedef enum {
    MSG_BANNER_TITLE = 0,
    MSG_EDITION,
    MSG_CURRENCY_LBL,
    MSG_MENU_HDR,
    MSG_MENU_ADD,
    MSG_MENU_VIEW,
    MSG_MENU_DEL,
    MSG_MENU_EDIT,
    MSG_MENU_BAL_HAS,
    MSG_MENU_BAL_NO,
    MSG_MENU_EXPORT,
    MSG_MENU_DEL_REPORT,
    MSG_MENU_UNDO,
    MSG_MENU_EXIT_HAS,
    MSG_MENU_EXIT_NO,
    MSG_CHOICE_6,
    MSG_CHOICE_5,
    MSG_ENTER_NUMBER,
    MSG_INVALID_6,
    MSG_INVALID_5,
    MSG_CURR_Q,
    MSG_CURR_HINT,
    MSG_CURR_CUR,
    MSG_CURR_PROMPT,
    MSG_CURR_ERR,
    MSG_BAL_Q,
    MSG_BAL_PROMPT,
    MSG_BAL_REQ,
    MSG_BAL_NONNEG,
    MSG_THANKS,
    MSG_BAL_HDR,
    MSG_BAL_NEW,
    MSG_BAL_CUR,
    MSG_BAL_CHANGED,
    MSG_BAL_SAVE_ERR,
    MSG_CONF_PREFIX,
    MSG_CONF_YN,
    MSG_CANCELLED,
    MSG_EMPTY_LIST,
    MSG_TBL_HDR,
    MSG_NO_VALID_RECS,
    MSG_NET_WT,
    MSG_ELEMENTS,
    MSG_BASE,
    MSG_TAX,
    MSG_BALANCE,
    MSG_REMAINING,
    MSG_LEDGER_HDR,
    MSG_STREAM_ERR,
    MSG_MARK_ONLY_LETTERS,
    MSG_WT_UNIT_PROMPT,
    MSG_WT_POS_ERR,
    MSG_WT_UNIT_ERR,
    MSG_ADD_HDR,
    MSG_DESC_PROMPT,
    MSG_DATE_PROMPT,
    MSG_DATE_INVALID,
    MSG_DATE_FUTURE,
    MSG_DATE_LBL,
    MSG_MARK_PROMPT,
    MSG_WT_PROMPT,
    MSG_ELEM_PROMPT,
    MSG_BASE_PROMPT,
    MSG_TAX_PROMPT,
    MSG_DESC_BLANK,
    MSG_ELEM_ERR,
    MSG_TAX_ERR,
    MSG_MARK_LBL,
    MSG_SKIPPED_EDIT,
    MSG_NET_WT_LBL,
    MSG_BASE_TOTAL_LBL,
    MSG_TOTAL_DUE_LBL,
    MSG_PREVIEW_HDR,
    MSG_ACTION_ADD,
    MSG_FILE_WRITE_ERR,
    MSG_ALERT_EXCEEDED,
    MSG_ALERT_REDIRECT,
    MSG_SAVED_ADDED,
    MSG_EDIT_HDR,
    MSG_SELECT_EDIT,
    MSG_INVALID_NUM,
    MSG_CHOOSE_BETWEEN,
    MSG_AND,
    MSG_EDIT_DESC_PROMPT,
    MSG_EDIT_DATE_PROMPT,
    MSG_EDIT_MARK_PROMPT,
    MSG_EDIT_WT_PROMPT,
    MSG_EDIT_ELEM_PROMPT,
    MSG_EDIT_BASE_PROMPT,
    MSG_EDIT_TAX_PROMPT,
    MSG_ACTION_SAVE,
    MSG_FILE_OPEN_ERR,
    MSG_TEMP_FILE_ERR,
    MSG_ENTRY_NOT_FOUND,
    MSG_FILE_UPD_ERR,
    MSG_EDITED_ENTRY,
    MSG_DEL_HDR,
    MSG_SELECT_DEL,
    MSG_ACTION_DEL,
    MSG_DELETED_ENTRY,
    MSG_ACTION_DEL_REPORT,
    MSG_REPORT_DELETED,
    MSG_REPORT_DEL_ERR,
    MSG_RETURN_TO_MENU,
    MSG_RETURN_PROMPT,
    MSG_RETURN_INVALID,
    MSG_COUNT
} MsgId;

typedef enum {
    FILTER_ALL = 0,
    FILTER_QUERY = 1,
    FILTER_MONTH = 2,
    FILTER_WEIGHTED = 3
} FilterMode;

typedef struct {
    FilterMode mode;
    char token[MAX_DESC];
} ExpenseFilter;

typedef struct {
    int valid;
    int has_balance;
    double balance_val;
    char *csv_data;
    size_t csv_len;
} UndoSnapshot;

typedef struct {
    const char *code;
    const char *display_name;
    const char *aliases[6];
    const char *msgs[MSG_COUNT];
} LanguagePack;

typedef struct {
    char code[16];
    char label[MAX_LANG];
    const LanguagePack *pack;
} ActiveLanguage;

typedef struct {
    char date[MAX_DATE]; /* DD/MM/YYYY */
    char description[MAX_DESC];
    char mark[MAX_MARK];
    int has_net_weight;
    double net_weight; /* Total net weight in weight_unit for this expense entry */
    char weight_unit[4]; /* "kg" or "g" */
    int elements;
    double base_amount; /* Per element */
    double tax_percent;
} Expense;

typedef struct {
    const char *key;
    const char *symbol;
} CurrencyMap;

static const LanguagePack PACK_EN = {
    "en", "English",
    { "english", "eng", "en-us", "en-gb", NULL, NULL },
    {
        "LEDGER // EXPENSE & TAX TRACKER",
        "Free Software Edition (GPLv3)",
        "Currency",
        "[ MENU ]",
        "1  [+ ADD]   Add expense (date, mark & net wt opt, elem, base & tax)",
        "2  [# VIEW]  View dates, marks, net weights, elements & totals",
        "3  [- DEL]   Delete an existing expense",
        "4  [~ EDIT]  Edit expense (date, mark & net weight)",
        "5  [$ BAL]   Change balance",
        "4  [$ BAL]   Change balance",
        "E  [> EXP]   Export summary report to report_summary.txt",
        "D  [x DELR]  Delete existing summary report (report_summary.txt)",
        "U  [< UNDO]  Undo last delete, edit, or balance change",
        "6  [x EXIT]  Quit application",
        "5  [x EXIT]  Quit application",
        "Choice (1-6, E, D, U): ",
        "Choice (1-5, E, D, U): ",
        "[ERROR] Please enter a valid number or command.",
        "[WARN] Invalid choice. Pick 1-6, E, D, or U.",
        "[WARN] Invalid choice. Pick 1-5, E, or U.",
        "what is your currency?",
        "Supported: USD($), EUR(€), GBP(£), JPY/CNY(¥), KRW(₩), INR(₹), RUB(₽), PHP(₱), TRY(₺), UAH(₴), THB(฿), VND(₫), NGN(₦), ILS(₪), KZT(₸), GEL(₾), AZN(₼)",
        "Current currency",
        "Currency: ",
        "[ERROR] Unsupported currency. Enter a supported code, name, or symbol only.",
        "what is your start balance? (required)",
        "Start balance",
        "[REQUIRED] You must enter a start balance (0 or higher).",
        "[ERROR] Enter a valid non-negative number (0 or higher).",
        "thank you for using the app",
        "[ $ CHANGE BALANCE ]",
        "Enter new balance",
        "Current Balance",
        "[SAVED] Balance changed to",
        "[ERROR] Could not save balance file.",
        "Are you sure you want to",
        "(y/n):",
        "[CANCELLED] Action cancelled.",
        "[EMPTY] No expenses found yet. Pick option 1 to add one.",
        "| #  | Date       | Item       | Mark     | Wt     |       Base |        Tax |      Total |",
        "| No valid expense records in file.                                                           |",
        "Net Wt",
        "Elements",
        "Base",
        "Tax",
        "Balance",
        "Remaining",
        "[ # EXPENSE LEDGER ]",
        "[ERROR] Input stream failed.",
        "[ERROR] Mark must contain letters only, or press Enter to skip.",
        "   Weight unit (kg or g, default kg): ",
        "[ERROR] Enter a weight greater than 0 or press Enter to skip.",
        "[ERROR] Choose 'kg' or 'g' (or Enter for kg).",
        "[+ NEW EXPENSE ENTRY ]",
        "1. Description (no commas): ",
        "2. Date DD/MM/YYYY (optional, Enter for today): ",
        "[ERROR] Enter a valid date in DD/MM/YYYY format or press Enter for today.",
        "[ERROR] Date cannot be in the future.",
        "Date",
        "3. Mark / Brand (optional, letters only, Enter to skip): ",
        "4. Net weight value (optional, Enter to skip): ",
        "5. Number of elements: ",
        "6. Base amount per element",
        "7. Tax rate (%, e.g. 19 or 0): ",
        "[WARN] Description cannot be blank.",
        "[ERROR] Enter a valid number of elements (1+).",
        "[ERROR] Enter a valid non-negative tax rate.",
        "Mark",
        "Skipped (can add later in Edit)",
        "Net Weight",
        "Base Total",
        "Total Due",
        "Summary Preview:",
        "ADD",
        "[ERROR] Cannot write to",
        "[ALERT] BALANCE EXCEEDED by",
        "Taking you to your expenses...",
        "[SAVED] Added",
        "[ ~ EDIT EXPENSE ]",
        "Select entry # to edit (0 to cancel): ",
        "[ERROR] Invalid number.",
        "[ERROR] Choose a number between",
        "and",
        "1. New description (no commas): ",
        "2. New date DD/MM/YYYY (optional, Enter for today): ",
        "3. Mark / brand (optional, letters only, Enter to skip/clear): ",
        "4. Net weight value (optional, Enter to skip/clear): ",
        "5. New number of elements: ",
        "6. New base amount per element",
        "7. New tax rate (%, e.g. 19 or 0): ",
        "SAVE changes to",
        "[ERROR] Cannot open",
        "[ERROR] Cannot create temporary file.",
        "[ERROR] Entry not found",
        "[ERROR] Failed to update",
        "[UPDATED] Edited expense",
        "[ - DELETE EXPENSE ]",
        "Select entry # to remove (0 to finish): ",
        "DELETE expense",
        "[DELETED] Removed expense",
        "DELETE summary report",
        "[DELETED] Summary report removed.",
        "[ERROR] Could not delete summary report.",
        "1  [<- MENU] Return to menu",
        "Choose 1 to return to menu: ",
        "[WARN] Enter 1 to return to menu."
    }
};

static const LanguagePack PACK_FR = {
    "fr", "Francais",
    { "french", "francais", "fra", "fr-fr", "fr-ca", NULL },
    {
        "REGISTRE // SUIVI DES DEPENSES & TAXES",
        "Edition Logiciel Libre (GPLv3)",
        "Devise",
        "[ MENU ]",
        "1  [+ AJOUT] Ajouter depense (date, marque/poids opt, elem, base & taxe)",
        "2  [# VOIR]  Voir dates, marques, poids nets, elements & totaux",
        "3  [- SUPPR] Supprimer une depense existante",
        "4  [~ MODIF] Modifier une depense (date, marque & poids net)",
        "5  [$ SOLDE] Modifier le solde",
        "4  [$ SOLDE] Modifier le solde",
        "E  [> EXP]   Exporter rapport vers report_summary.txt",
        "D  [x SUPPR] Supprimer le rapport existant (report_summary.txt)",
        "U  [< UNDO]  Annuler derniere suppression, modif ou solde",
        "6  [x QUITT] Quitter l'application",
        "5  [x QUITT] Quitter l'application",
        "Choix (1-6, E, D, U) : ",
        "Choix (1-5, E, D, U) : ",
        "[ERREUR] Veuillez saisir un nombre ou une commande valide.",
        "[ATTENTION] Choix invalide. Choisissez 1-6, E, D ou U.",
        "[ATTENTION] Choix invalide. Choisissez 1-5, E, D ou U.",
        "quelle est votre devise ?",
        "Devises prises en charge : USD($), EUR(€), GBP(£), JPY/CNY(¥), KRW(₩), INR(₹), RUB(₽), PHP(₱), TRY(₺), UAH(₴), THB(฿), VND(₫), NGN(₦), ILS(₪), KZT(₸), GEL(₾), AZN(₼)",
        "Devise actuelle",
        "Devise : ",
        "[ERREUR] Devise non prise en charge. Saisissez uniquement un code, nom ou symbole valide.",
        "quel est votre solde de depart ? (obligatoire)",
        "Solde de depart",
        "[OBLIGATOIRE] Saisissez un solde de depart (0 ou plus).",
        "[ERREUR] Saisissez un nombre valide positif ou nul.",
        "merci d'avoir utilise l'application",
        "[ $ MODIFIER LE SOLDE ]",
        "Nouveau solde",
        "Solde actuel",
        "[ENREGISTRE] Solde modifie a",
        "[ERREUR] Impossible d'enregistrer le solde.",
        "Voulez-vous vraiment",
        "(o/n):",
        "[ANNULE] Action annulee.",
        "[VIDE] Aucune depense enregistree. Choisissez 1 pour en ajouter.",
        "| #  | Date       | Article    | Marque   | Poids  |       Base |       Taxe |      Total |",
        "| Aucun enregistrement de depense valide dans le fichier.                                     |",
        "Poids net",
        "Elements",
        "Base",
        "Taxe",
        "Solde",
        "Restant",
        "[ # REGISTRE DES DEPENSES ]",
        "[ERREUR] Echec du flux d'entree.",
        "[ERREUR] La marque ne doit contenir que des lettres, ou Entree pour ignorer.",
        "   Unite de poids (kg ou g, defaut kg) : ",
        "[ERREUR] Saisissez un poids positif ou appuyez sur Entree pour ignorer.",
        "[ERREUR] Choisissez 'kg' ou 'g' (ou Entree pour kg).",
        "[+ NOUVELLE DEPENSE ]",
        "1. Description (sans virgules) : ",
        "2. Date JJ/MM/AAAA (optionnel, Entree pour aujourd'hui) : ",
        "[ERREUR] Saisissez une date valide au format JJ/MM/AAAA ou Entree pour aujourd'hui.",
        "[ERREUR] La date ne peut pas etre dans le futur.",
        "Date",
        "3. Marque (optionnel, lettres uniquement, Entree pour ignorer) : ",
        "4. Poids net (optionnel, Entree pour ignorer) : ",
        "5. Nombre d'elements : ",
        "6. Montant de base par element",
        "7. Taux de taxe (%, ex. 19 ou 0) : ",
        "[ATTENTION] La description est requise.",
        "[ERREUR] Saisissez un nombre d'elements valide (1+).",
        "[ERREUR] Saisissez un taux de taxe valide positif ou nul.",
        "Marque",
        "Ignoree (modifiable dans Modifier)",
        "Poids net",
        "Total de base",
        "Total a payer",
        "Apercu du resume :",
        "AJOUTER",
        "[ERREUR] Impossible d'ecrire dans",
        "[ALERTE] SOLDE DEPASSE de",
        "Redirection vers vos depenses...",
        "[ENREGISTRE] Ajout de",
        "[ ~ MODIFIER UNE DEPENSE ]",
        "Numero de depense a modifier (0 pour annuler) : ",
        "[ERREUR] Numero invalide.",
        "[ERREUR] Choisissez un numero entre",
        "et",
        "1. Nouvelle description (sans virgules) : ",
        "2. Nouvelle date JJ/MM/AAAA (optionnel, Entree pour aujourd'hui) : ",
        "3. Marque (optionnel, lettres uniquement, Entree pour ignorer/effacer) : ",
        "4. Nouveau poids net (optionnel, lettres uniquement, Entree pour ignorer/effacer) : ",
        "5. Nouveau nombre d'elements : ",
        "6. Nouveau montant de base par element",
        "7. Nouveau taux de taxe (%, ex. 19 ou 0) : ",
        "ENREGISTRER les modifications de",
        "[ERREUR] Impossible d'ouvrir",
        "[ERREUR] Impossible de creer le fichier temporaire.",
        "[ERREUR] Entree introuvable",
        "[ERREUR] Echec de la mise a jour de",
        "[MIS A JOUR] Depense modifiee",
        "[ - SUPPRIMER UNE DEPENSE ]",
        "Numero de depense a supprimer (0 pour terminer) : ",
        "SUPPRIMER la depense",
        "[SUPPRIME] Depense supprimee",
        "SUPPRIMER le rapport resume",
        "[SUPPRIME] Rapport resume supprime.",
        "[ERREUR] Impossible de supprimer le rapport resume.",
        "1  [<- MENU] Retour au menu",
        "Choisissez 1 pour retourner au menu : ",
        "[ATTENTION] Saisissez 1 pour retourner au menu."
    }
};

static const LanguagePack PACK_ES = {
    "es", "Espanol",
    { "spanish", "espanol", "spa", "es-es", "es-mx", NULL },
    {
        "LIBRO // SEGUIMIENTO DE GASTOS E IMPUESTOS",
        "Edicion Software Libero (GPLv3)",
        "Moneda",
        "[ MENU ]",
        "1  [+ ANAD]  Anadir gasto (fecha, marca/peso opc, elem, base e imp.)",
        "2  [# VER]   Ver fechas, marcas, pesos netos, elementos y totales",
        "3  [- BORR]  Eliminar un gasto existente",
        "4  [~ EDIT]  Editar gasto (fecha, marca y peso neto)",
        "5  [$ SALD]  Cambiar saldo",
        "4  [$ SALD]  Cambiar saldo",
        "E  [> EXP]   Exportar resumen a report_summary.txt",
        "D  [x BORR]  Eliminar informe existente (report_summary.txt)",
        "U  [< UNDO]  Deshacer ultimo borrado, edicion o saldo",
        "6  [x SALIR] Salir de la aplicacion",
        "5  [x SALIR] Salir de la aplicacion",
        "Opcion (1-6, E, D, U): ",
        "Opcion (1-5, E, D, U): ",
        "[ERROR] Introduce un numero o comando valido.",
        "[AVISO] Opcion no valida. Elige 1-6, E, D o U.",
        "[AVISO] Opcion no valida. Elige 1-5, E, D o U.",
        "cual es tu moneda?",
        "Admitidas: USD($), EUR(€), GBP(£), JPY/CNY(¥), KRW(₩), INR(₹), RUB(₽), PHP(₱), TRY(₺), UAH(₴), THB(฿), VND(₫), NGN(₦), ILS(₪), KZT(₸), GEL(₾), AZN(₼)",
        "Moneda actual",
        "Moneda: ",
        "[ERROR] Moneda no admitida. Introduce solo un codigo, nombre o simbolo valido.",
        "cual es tu saldo inicial? (obligatorio)",
        "Saldo inicial",
        "[OBLIGATORIO] Debes introducir un saldo inicial (0 o mayor).",
        "[ERROR] Introduce un numero valido mayor o igual que 0.",
        "gracias por usar la aplicacion",
        "[ $ CAMBIAR SALDO ]",
        "Nuevo saldo",
        "Saldo actual",
        "[GUARDADO] Saldo cambiado a",
        "[ERROR] No se pudo guardar el archivo de saldo.",
        "Seguro que deseas",
        "(s/n):",
        "[CANCELADO] Accion cancelada.",
        "[VACIO] Aun no hay gastos. Elige la opcion 1 para anadir uno.",
        "| #  | Fecha      | Articulo   | Marca    | Peso   |       Base |    Impuest |      Total |",
        "| No hay registros de gastos validos en el archivo.                                             |",
        "Peso neto",
        "Elementos",
        "Base",
        "Impuesto",
        "Saldo",
        "Restante",
        "[ # REGISTRO DE GASTOS ]",
        "[ERROR] Fallo en el flujo de entrada.",
        "[ERROR] La marca solo debe contener letras, o pulsa Entrar para omitir.",
        "   Unidad de peso (kg o g, por defecto kg): ",
        "[ERROR] Introduce un peso mayor que 0 o pulsa Entrar para omitir.",
        "[ERROR] Elige 'kg' o 'g' (o Entrar para kg).",
        "[+ NUEVO GASTO ]",
        "1. Descripcion (sin comas): ",
        "2. Fecha DD/MM/AAAA (opcional, Entrar para hoy): ",
        "[ERROR] Introduce una fecha valida en formato DD/MM/AAAA o pulsa Entrar para hoy.",
        "[ERROR] La fecha no puede ser futura.",
        "Fecha",
        "3. Marca (opcional, solo letras, Entrar para omitir): ",
        "4. Valor de peso neto (opcional, Entrar para omitir): ",
        "5. Numero de elementos: ",
        "6. Importe base por elemento",
        "7. Tasa de impuesto (%, ej. 19 o 0): ",
        "[AVISO] La descripcion no puede estar vacia.",
        "[ERROR] Introduce un numero de elementos valido (1+).",
        "[ERROR] Introduce una tasa de impuesto valida mayor o igual que 0.",
        "Marca",
        "Omitida (puedes anadirla luego en Editar)",
        "Peso neto",
        "Total base",
        "Total a pagar",
        "Vista previa del resumen:",
        "ANADIR",
        "[ERROR] No se puede escribir en",
        "[ALERTA] SALDO SUPERADO por",
        "Llevandote a tus gastos...",
        "[GUARDADO] Anadido",
        "[ ~ EDITAR GASTO ]",
        "Selecciona # de gasto a editar (0 para cancelar): ",
        "[ERROR] Numero no valido.",
        "[ERROR] Elige un numero entre",
        "y",
        "1. Nueva descripcion (sin comas): ",
        "2. Nueva fecha DD/MM/AAAA (opcional, Entrar para hoy): ",
        "3. Nueva marca (opcional, solo letras, Entrar para omitir/borrar): ",
        "4. Nuevo peso neto (opcional, solo letras, Entrar para omitir/borrar): ",
        "5. Nuevo numero de elementos: ",
        "6. Nuevo importe base por elemento",
        "7. Nueva tasa de impuesto (%, ej. 19 o 0): ",
        "GUARDAR cambios en",
        "[ERROR] No se puede abrir",
        "[ERROR] No se puede crear el archivo temporal.",
        "[ERROR] Entrada no encontrada",
        "[ERROR] Error al actualizar",
        "[ACTUALIZADO] Gasto editado",
        "[ - ELIMINAR GASTO ]",
        "Selecciona # de gasto a eliminar (0 para terminar): ",
        "ELIMINAR gasto",
        "[ELIMINADO] Gasto eliminado",
        "ELIMINAR informe resumen",
        "[ELIMINADO] Informe resumen eliminado.",
        "[ERROR] No se pudo eliminar el informe resumen.",
        "1  [<- MENU] Volver al menu",
        "Elige 1 para volver al menu: ",
        "[AVISO] Introduce 1 para volver al menu."
    }
};

static const LanguagePack PACK_IT = {
    "it", "Italiano",
    { "italian", "italiano", "ita", "it-it", NULL, NULL },
    {
        "REGISTRO // SPESE E TASSE",
        "Edizione Software Libero (GPLv3)",
        "Valuta",
        "[ MENU ]",
        "1  [+ AGG]   Aggiungi spesa (data, marca/peso opz, elem, base e tasse)",
        "2  [# VEDI]  Visualizza date, marche, pesi netti, elementi e totali",
        "3  [- ELIM]  Elimina una spesa esistente",
        "4  [~ MOD]   Modifica spesa (data, marca e peso netto)",
        "5  [$ SALDO] Cambia saldo",
        "4  [$ SALDO] Cambia saldo",
        "E  [> EXP]   Esporta riepilogo in report_summary.txt",
        "D  [x ELIM]  Elimina riepilogo esistente (report_summary.txt)",
        "U  [< UNDO]  Annulla ultima eliminazione, modifica o saldo",
        "6  [x ESCI]  Esci dall'applicazione",
        "5  [x ESCI]  Esci dall'applicazione",
        "Scelta (1-6, E, D, U): ",
        "Scelta (1-5, E, D, U): ",
        "[ERRORE] Inserisci un numero o comando valido.",
        "[AVVISO] Scelta non valida. Scegli 1-6, E, D o U.",
        "[AVVISO] Scelta non valida. Scegli 1-5, E, D o U.",
        "qual e la tua valuta?",
        "Supportate: USD($), EUR(€), GBP(£), JPY/CNY(¥), KRW(₩), INR(₹), RUB(₽), PHP(₱), TRY(₺), UAH(₴), THB(฿), VND(₫), NGN(₦), ILS(₪), KZT(₸), GEL(₾), AZN(₼)",
        "Valuta attuale",
        "Valuta: ",
        "[ERRORE] Valuta non supportata. Inserisci solo un codice, nome o simbolo valido.",
        "qual e il tuo saldo iniziale? (obbligatorio)",
        "Saldo iniziale",
        "[OBBLIGATORIO] Devi inserire un saldo iniziale (0 o superiore).",
        "[ERRORE] Inserisci un numero valido maggiore o uguale a 0.",
        "grazie per aver usato l'applicazione",
        "[ $ CAMBIA SALDO ]",
        "Nuovo saldo",
        "Saldo attuale",
        "[SALVATO] Saldo modificato in",
        "[ERRORE] Impossibile salvare il file del saldo.",
        "Sei sicuro di voler",
        "(s/n):",
        "[ANNULLATO] Azione annullata.",
        "[VUOTO] Nessuna spesa trovata. Scegli l'opzione 1 per aggiungerne una.",
        "| #  | Data       | Voce       | Marca    | Peso   |       Base |     Tasse  |      Totale |",
        "| Nessun record di spesa valido nel file.                                                       |",
        "Peso netto",
        "Elementi",
        "Base",
        "Tasse",
        "Saldo",
        "Rimanente",
        "[ # REGISTRO SPESE ]",
        "[ERRORE] Flusso di input non riuscito.",
        "[ERRORE] La marca deve contenere solo lettere, oppure premi Invio per saltare.",
        "   Unita di peso (kg o g, predefinito kg): ",
        "[ERRORE] Inserisci un peso maggiore di 0 o premi Invio per saltare.",
        "[ERRORE] Scegli 'kg' o 'g' (oppure Invio per kg).",
        "[+ NUOVA SPESA ]",
        "1. Descrizione (senza virgole): ",
        "2. Data GG/MM/AAAA (opzionale, Invio per oggi): ",
        "[ERRORE] Inserisci una data valida nel formato GG/MM/AAAA o premi Invio per oggi.",
        "[ERRORE] La data non puo essere nel futuro.",
        "Data",
        "3. Marca (opzionale, solo lettere, Invio per saltare): ",
        "4. Valore peso netto (opzionale, Invio per saltare): ",
        "5. Numero di elementi: ",
        "6. Importo base per elemento",
        "7. Aliquota fiscale (%, es. 19 o 0): ",
        "[AVVISO] La descrizione non puo essere vuota.",
        "[ERRORE] Inserisci un numero di elementi valido (1+).",
        "[ERRORE] Inserisci un'aliquota fiscale valida maggiore o uguale a 0.",
        "Marca",
        "Saltata (puoi aggiungerla dopo in Modifica)",
        "Peso netto",
        "Totale base",
        "Totale dovuto",
        "Anteprima riepilogo:",
        "AGGIUNGI",
        "[ERRORE] Impossibile scrivere su",
        "[AVVISO] SALDO SUPERATO di",
        "Reindirizzamento alle tue spese...",
        "[SALVATO] Aggiunto",
        "[ ~ MODIFICA SPESA ]",
        "Seleziona # spesa da modificare (0 per annullare): ",
        "[ERRORE] Numero non valido.",
        "[ERRORE] Scegli un numero tra",
        "e",
        "1. Nuova descrizione (senza virgole): ",
        "2. Nuova data GG/MM/AAAA (opzionale, Invio per oggi): ",
        "3. Nuova marca (opzionale, solo lettere, Invio per saltare/cancellare): ",
        "4. Nuovo peso netto (opzionale, solo lettere, Invio per saltare/cancellare): ",
        "5. Nuovo numero di elementi: ",
        "6. Nuovo importo base per elemento",
        "7. Nuova aliquota fiscale (%, es. 19 o 0): ",
        "SALVA modifiche a",
        "[ERRORE] Impossibile aprire",
        "[ERRORE] Impossibile creare il file temporaneo.",
        "[ERRORE] Voce non trovata",
        "[ERRORE] Aggiornamento non riuscito per",
        "[AGGIORNATO] Modificata spesa",
        "[ - ELIMINA SPESA ]",
        "Seleziona # spesa da rimuovere (0 per terminare): ",
        "ELIMINA spesa",
        "[ELIMINATO] Rimossa spesa",
        "ELIMINA riepilogo",
        "[ELIMINATO] Riepilogo eliminato.",
        "[ERRORE] Impossibile eliminare il riepilogo.",
        "1  [<- MENU] Torna al menu",
        "Scegli 1 per tornare al menu: ",
        "[AVVISO] Inserisci 1 per tornare al menu."
    }
};

static const LanguagePack *const BUILTIN_PACKS[] = {
    &PACK_EN,
    &PACK_FR,
    &PACK_ES,
    &PACK_IT
};

static const CurrencyMap CURRENCY_MAP[] = {
    { "usd", "$" }, { "$", "$" }, { "dollar", "$" }, { "dollars", "$" },
    { "us dollar", "$" }, { "us dollars", "$" }, { "american dollar", "$" },
    { "eur", "\xE2\x82\xAC" }, { "\xE2\x82\xAC", "\xE2\x82\xAC" }, { "euro", "\xE2\x82\xAC" }, { "euros", "\xE2\x82\xAC" },
    { "gbp", "\xC2\xA3" }, { "\xC2\xA3", "\xC2\xA3" }, { "pound", "\xC2\xA3" }, { "pounds", "\xC2\xA3" },
    { "pound sterling", "\xC2\xA3" }, { "sterling", "\xC2\xA3" }, { "british pound", "\xC2\xA3" },
    { "jpy", "\xC2\xA5" }, { "\xC2\xA5", "\xC2\xA5" }, { "yen", "\xC2\xA5" }, { "japanese yen", "\xC2\xA5" },
    { "cny", "\xC2\xA5" }, { "yuan", "\xC2\xA5" }, { "renminbi", "\xC2\xA5" },
    { "krw", "\xE2\x82\xA9" }, { "\xE2\x82\xA9", "\xE2\x82\xA9" }, { "won", "\xE2\x82\xA9" }, { "korean won", "\xE2\x82\xA9" },
    { "inr", "\xE2\x82\xB9" }, { "\xE2\x82\xB9", "\xE2\x82\xB9" }, { "rupee", "\xE2\x82\xB9" }, { "rupees", "\xE2\x82\xB9" }, { "indian rupee", "\xE2\x82\xB9" },
    { "rub", "\xE2\x82\xBD" }, { "\xE2\x82\xBD", "\xE2\x82\xBD" }, { "ruble", "\xE2\x82\xBD" }, { "rubles", "\xE2\x82\xBD" }, { "rouble", "\xE2\x82\xBD" }, { "roubles", "\xE2\x82\xBD" },
    { "php", "\xE2\x82\xB1" }, { "\xE2\x82\xB1", "\xE2\x82\xB1" }, { "peso", "\xE2\x82\xB1" }, { "pesos", "\xE2\x82\xB1" },
    { "try", "\xE2\x82\xBA" }, { "\xE2\x82\xBA", "\xE2\x82\xBA" }, { "lira", "\xE2\x82\xBA" }, { "turkish lira", "\xE2\x82\xBA" },
    { "uah", "\xE2\x82\xB4" }, { "\xE2\x82\xB4", "\xE2\x82\xB4" }, { "hryvnia", "\xE2\x82\xB4" },
    { "thb", "\xE0\xB8\xBF" }, { "\xE0\xB8\xBF", "\xE0\xB8\xBF" }, { "baht", "\xE0\xB8\xBF" },
    { "vnd", "\xE2\x82\xAB" }, { "\xE2\x82\xAB", "\xE2\x82\xAB" }, { "dong", "\xE2\x82\xAB" },
    { "ngn", "\xE2\x82\xA6" }, { "\xE2\x82\xA6", "\xE2\x82\xA6" }, { "naira", "\xE2\x82\xA6" },
    { "ils", "\xE2\x82\xAA" }, { "\xE2\x82\xAA", "\xE2\x82\xAA" }, { "shekel", "\xE2\x82\xAA" }, { "shekels", "\xE2\x82\xAA" },
    { "kzt", "\xE2\x82\xB8" }, { "\xE2\x82\xB8", "\xE2\x82\xB8" }, { "tenge", "\xE2\x82\xB8" },
    { "gel", "\xE2\x82\xBE" }, { "\xE2\x82\xBE", "\xE2\x82\xBE" }, { "lari", "\xE2\x82\xBE" },
    { "azn", "\xE2\x82\xBC" }, { "\xE2\x82\xBC", "\xE2\x82\xBC" }, { "manat", "\xE2\x82\xBC" }
};

static int use_color(void) {
    const char *no_color = getenv("NO_COLOR");
    if (no_color != NULL && no_color[0] != '\0') {
        return 0;
    }
    return isatty(fileno(stdout)) != 0;
}

static const char *col(int enabled, const char *code) {
    return enabled ? code : "";
}

static void trim_whitespace(char *str) {
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) {
        str[--len] = '\0';
    }
    size_t start = 0;
    while (str[start] != '\0' && isspace((unsigned char)str[start])) {
        start++;
    }
    if (start > 0) {
        memmove(str, str + start, strlen(str + start) + 1);
    }
}

static int read_line_trimmed(char *buf, size_t size) {
    if (buf == NULL || size == 0) {
        return 0;
    }
    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return 0;
    }
    buf[strcspn(buf, "\r\n")] = '\0';
    trim_whitespace(buf);
    return 1;
}

static int parse_strict_int(const char *str, int min_val, int max_val, int *out_val) {
    char *endptr = NULL;
    long val;
    if (str == NULL || str[0] == '\0') {
        return 0;
    }
    errno = 0;
    val = strtol(str, &endptr, 10);
    if (errno == ERANGE || endptr == str || *endptr != '\0') {
        return 0;
    }
    if (val < (long)min_val || val > (long)max_val) {
        return 0;
    }
    *out_val = (int)val;
    return 1;
}

static int parse_strict_double(const char *str, double min_val, int strict_gt_min, double *out_val) {
    char *endptr = NULL;
    double val;
    if (str == NULL || str[0] == '\0') {
        return 0;
    }
    errno = 0;
    val = strtod(str, &endptr);
    if (errno == ERANGE || endptr == str || *endptr != '\0') {
        return 0;
    }
    if (strict_gt_min ? (val <= min_val) : (val < min_val)) {
        return 0;
    }
    *out_val = val;
    return 1;
}

static int is_leap_year(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

static int is_valid_calendar_date(int day, int month, int year) {
    static const int days_in_month[12] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };
    if (year < 1900 || year > 9999 || month < 1 || month > 12 || day < 1) {
        return 0;
    }
    int max_d = days_in_month[month - 1];
    if (month == 2 && is_leap_year(year)) {
        max_d = 29;
    }
    return day <= max_d;
}

static void get_today_dmy_parts(int *day, int *month, int *year) {
    time_t now = time(NULL);
    struct tm tm_buf;
    struct tm *tm_ptr = NULL;
#if defined(_WIN32)
    if (localtime_s(&tm_buf, &now) == 0) {
        tm_ptr = &tm_buf;
    }
#else
    if (localtime_r(&now, &tm_buf) != NULL) {
        tm_ptr = &tm_buf;
    }
#endif
    if (tm_ptr != NULL) {
        *day = tm_ptr->tm_mday;
        *month = tm_ptr->tm_mon + 1;
        *year = tm_ptr->tm_year + 1900;
    } else {
        *day = 1;
        *month = 1;
        *year = 1970;
    }
}

static void get_today_dmy_date(char *out, size_t size) {
    int d = 1, m = 1, y = 1970;
    get_today_dmy_parts(&d, &m, &y);
    snprintf(out, size, "%02d/%02d/%04d", d, m, y);
}

/* Returns 1 if (day, month, year) is strictly after today's local calendar date */
static int is_future_dmy_parts(int day, int month, int year) {
    int td = 1, tm = 1, ty = 1970;
    get_today_dmy_parts(&td, &tm, &ty);
    if (year != ty) {
        return year > ty;
    }
    if (month != tm) {
        return month > tm;
    }
    return day > td;
}

/* Parses user/file date inputs and normalizes valid calendar dates to DD/MM/YYYY.
 * Returns:
 *   1  : valid date normalized into norm_out (if non-NULL)
 *   0  : malformed / invalid calendar date
 *  -1  : valid calendar date, but strictly in the future (when allow_future == 0)
 */
static int parse_and_normalize_date_ex(const char *s, int allow_future,
                                       char *norm_out, size_t norm_size) {
    if (s == NULL) {
        return 0;
    }

    char cleaned[32];
    snprintf(cleaned, sizeof(cleaned), "%s", s);
    trim_whitespace(cleaned);
    if (cleaned[0] == '\0') {
        return 0;
    }

    int day = 0, month = 0, year = 0;
    int parsed = 0;

    /* Check for delimited numeric date: D/M/YYYY, DD-MM-YYYY, YYYY.MM.DD, etc. */
    char sep = '\0';
    int sep_count = 0;
    for (size_t i = 0; cleaned[i] != '\0'; i++) {
        unsigned char ch = (unsigned char)cleaned[i];
        if (ch == '/' || ch == '-' || ch == '.') {
            sep = (char)ch;
            sep_count++;
        } else if (!isdigit(ch)) {
            return 0;
        }
    }

    if (sep_count == 2) {
        char *p1 = strchr(cleaned, sep);
        char *p2 = (p1 != NULL) ? strchr(p1 + 1, sep) : NULL;
        if (p1 != NULL && p2 != NULL && strchr(p2 + 1, sep) == NULL) {
            *p1 = '\0';
            *p2 = '\0';
            int a = 0, b = 0, c = 0;
            if (parse_strict_int(cleaned, 1, 9999, &a) &&
                parse_strict_int(p1 + 1, 1, 9999, &b) &&
                parse_strict_int(p2 + 1, 1, 9999, &c)) {
                if (a >= 1900 && a <= 9999) {
                    /* YYYY-MM-DD or YYYY/MM/DD -> year=a, month=b, day=c */
                    year = a;
                    month = b;
                    day = c;
                    parsed = 1;
                } else if (c >= 1900 && c <= 9999) {
                    /* DD/MM/YYYY or DD-MM-YYYY -> day=a, month=b, year=c */
                    day = a;
                    month = b;
                    year = c;
                    parsed = 1;
                }
            }
        }
    } else if (sep_count == 0 && strlen(cleaned) == 8) {
        /* 8-digit compact date: try DDMMYYYY first, then YYYYMMDD */
        char d_s[3] = { cleaned[0], cleaned[1], '\0' };
        char m_s[3] = { cleaned[2], cleaned[3], '\0' };
        char y_s[5] = { cleaned[4], cleaned[5], cleaned[6], cleaned[7], '\0' };
        int d1 = 0, m1 = 0, y1 = 0;
        if (parse_strict_int(d_s, 1, 31, &d1) &&
            parse_strict_int(m_s, 1, 12, &m1) &&
            parse_strict_int(y_s, 1900, 9999, &y1) &&
            is_valid_calendar_date(d1, m1, y1)) {
            day = d1;
            month = m1;
            year = y1;
            parsed = 1;
        } else {
            char y2_s[5] = { cleaned[0], cleaned[1], cleaned[2], cleaned[3], '\0' };
            char m2_s[3] = { cleaned[4], cleaned[5], '\0' };
            char d2_s[3] = { cleaned[6], cleaned[7], '\0' };
            int y2 = 0, m2 = 0, d2 = 0;
            if (parse_strict_int(y2_s, 1900, 9999, &y2) &&
                parse_strict_int(m2_s, 1, 12, &m2) &&
                parse_strict_int(d2_s, 1, 31, &d2) &&
                is_valid_calendar_date(d2, m2, y2)) {
                year = y2;
                month = m2;
                day = d2;
                parsed = 1;
            }
        }
    }

    if (!parsed || !is_valid_calendar_date(day, month, year)) {
        return 0;
    }

    if (!allow_future && is_future_dmy_parts(day, month, year)) {
        return -1;
    }

    if (norm_out != NULL && norm_size > 0) {
        snprintf(norm_out, norm_size, "%02d/%02d/%04d", day, month, year);
    }
    return 1;
}

static int is_valid_dmy_date(const char *s) {
    return parse_and_normalize_date_ex(s, 1, NULL, 0) == 1;
}

static int is_valid_iso_date(const char *s) {
    if (s == NULL || strlen(s) != 10) {
        return 0;
    }
    for (int i = 0; i < 10; i++) {
        if (i == 4 || i == 7) {
            if (s[i] != '-') {
                return 0;
            }
        } else if (!isdigit((unsigned char)s[i])) {
            return 0;
        }
    }
    int year = (s[0] - '0') * 1000 + (s[1] - '0') * 100 +
               (s[2] - '0') * 10 + (s[3] - '0');
    int month = (s[5] - '0') * 10 + (s[6] - '0');
    int day = (s[8] - '0') * 10 + (s[9] - '0');
    return is_valid_calendar_date(day, month, year);
}

static void print_spaces(int count) {
    for (int i = 0; i < count; i++) {
        putchar(' ');
    }
}

/* Prints a line horizontally centered using its visible character length */
static void print_centered(int term_w, int vis_len, const char *prefix,
                           const char *plain_text, const char *suffix) {
    int pad = (term_w - vis_len) / 2;
    if (pad < 0) {
        pad = 0;
    }
    print_spaces(pad);
    printf("%s%s%s\n", prefix, plain_text, suffix);
}

static void print_prompt_indent(int term_w, int vis_prompt_len, const char *bg) {
    int pad = (term_w - vis_prompt_len) / 2;
    if (pad < 0) {
        pad = 0;
    }
    printf("%s", bg);
    print_spaces(pad);
}

static void begin_black_screen(int color) {
    if (color) {
        printf("%s%s", CLR_SCR, BG_BLK);
    }
    fflush(stdout);
}

static void end_black_screen(int color) {
    printf("%s", col(color, RST));
    if (color) {
        printf("%s", CLR_SCR);
    }
    fflush(stdout);
}

static void sanitize_no_commas(char *str) {
    for (size_t i = 0; str[i] != '\0'; i++) {
        if (str[i] == ',') {
            str[i] = ';';
        }
    }
}

/* Returns 1 if str is non-empty and contains only ASCII letters and spaces */
static int is_letters_only(const char *str) {
    if (str == NULL || str[0] == '\0') {
        return 0;
    }
    for (size_t i = 0; str[i] != '\0'; i++) {
        unsigned char ch = (unsigned char)str[i];
        if (!isalpha(ch) && ch != ' ') {
            return 0;
        }
    }
    return 1;
}

static void to_lower_copy(const char *src, char *dst, size_t size) {
    size_t i = 0;
    while (src[i] != '\0' && i + 1 < size) {
        dst[i] = (char)tolower((unsigned char)src[i]);
        i++;
    }
    dst[i] = '\0';
}

static int contains_case_insensitive(const char *haystack, const char *needle) {
    char h_low[MAX_LINE];
    char n_low[MAX_DESC];
    if (needle == NULL || needle[0] == '\0') {
        return 1;
    }
    if (haystack == NULL) {
        return 0;
    }
    to_lower_copy(haystack, h_low, sizeof(h_low));
    to_lower_copy(needle, n_low, sizeof(n_low));
    return strstr(h_low, n_low) != NULL;
}

/* Matches ONLY supported language codes, display names, or aliases */
static const LanguagePack *find_pack_by_token(const char *token) {
    char lower[MAX_LANG];
    to_lower_copy(token, lower, sizeof(lower));

    size_t pack_count = sizeof(BUILTIN_PACKS) / sizeof(BUILTIN_PACKS[0]);
    for (size_t i = 0; i < pack_count; i++) {
        const LanguagePack *p = BUILTIN_PACKS[i];
        char lower_name[MAX_LANG];
        to_lower_copy(p->display_name, lower_name, sizeof(lower_name));

        if (strcmp(lower, p->code) == 0 || strcmp(lower, lower_name) == 0) {
            return p;
        }
        for (size_t a = 0; a < 6 && p->aliases[a] != NULL; a++) {
            if (strcmp(lower, p->aliases[a]) == 0) {
                return p;
            }
        }
    }
    return NULL;
}

/* Returns 1 if raw_input is empty (keep default/current) or matches a supported language;
 * returns 0 for numbers, random letters, or unmapped words.
 */
static int configure_language(ActiveLanguage *lang, const char *raw_input) {
    char cleaned[MAX_LANG];
    snprintf(cleaned, sizeof(cleaned), "%s", raw_input);
    trim_whitespace(cleaned);

    if (cleaned[0] == '\0') {
        snprintf(lang->code, sizeof(lang->code), "en");
        snprintf(lang->label, sizeof(lang->label), "English");
        lang->pack = &PACK_EN;
        return 1;
    }

    const LanguagePack *matched = find_pack_by_token(cleaned);
    if (matched != NULL) {
        snprintf(lang->code, sizeof(lang->code), "%s", matched->code);
        snprintf(lang->label, sizeof(lang->label), "%s", matched->display_name);
        lang->pack = matched;
        return 1;
    }

    return 0;
}

static const char *msg(const ActiveLanguage *lang, MsgId id) {
    if (lang != NULL && lang->pack != NULL && id >= 0 && id < MSG_COUNT) {
        return lang->pack->msgs[id];
    }
    return PACK_EN.msgs[id];
}

static void wait_for_return_to_menu(const ActiveLanguage *lang, int color, int term_w, const char *bg) {
    const char *opt = msg(lang, MSG_RETURN_TO_MENU);
    const char *prm = msg(lang, MSG_RETURN_PROMPT);
    const char *err = msg(lang, MSG_RETURN_INVALID);
    const char *div = "------------------------------------------------------------------------------";
    char line[128];

    while (1) {
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(div), col(color, DIM), div, col(color, RST));
        print_centered(term_w, (int)strlen(opt), col(color, CYN), opt, col(color, RST));
        print_centered(term_w, (int)strlen(div), col(color, DIM), div, col(color, RST));

        print_prompt_indent(term_w, (int)strlen(prm), bg);
        printf("%s%s%s", col(color, BOLD), prm, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(line, sizeof(line))) {
            break;
        }

        if (strcmp(line, "1") == 0) {
            break;
        }

        print_centered(term_w, (int)strlen(err), col(color, YEL), err, col(color, RST));
    }
}

static void load_language_setting(ActiveLanguage *lang) {
    configure_language(lang, "en");
    FILE *fp = fopen(LANG_FILE, "r");
    if (fp != NULL) {
        char buf[MAX_LANG];
        if (fgets(buf, sizeof(buf), fp) != NULL) {
            buf[strcspn(buf, "\r\n")] = '\0';
            trim_whitespace(buf);
            if (buf[0] != '\0') {
                configure_language(lang, buf);
            }
        }
        fclose(fp);
    }
}

static void save_language_setting(const ActiveLanguage *lang) {
    FILE *fp = fopen(LANG_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%s\n", lang->label);
        fclose(fp);
    }
}

/* Accepts ONLY currencies present in CURRENCY_MAP; returns 1 if valid, 0 otherwise */
static int parse_known_currency(const char *raw, char *out, size_t size) {
    char cleaned[MAX_CURR];
    char lower[MAX_CURR];

    snprintf(cleaned, sizeof(cleaned), "%s", raw);
    trim_whitespace(cleaned);

    if (cleaned[0] == '\0') {
        return 0;
    }

    to_lower_copy(cleaned, lower, sizeof(lower));

    size_t map_count = sizeof(CURRENCY_MAP) / sizeof(CURRENCY_MAP[0]);
    for (size_t i = 0; i < map_count; i++) {
        if (strcmp(lower, CURRENCY_MAP[i].key) == 0) {
            snprintf(out, size, "%s", CURRENCY_MAP[i].symbol);
            return 1;
        }
    }

    return 0;
}

static void load_currency(char *out_curr, size_t size) {
    FILE *fp = fopen(CURRENCY_FILE, "r");
    if (fp != NULL) {
        char buf[MAX_CURR];
        if (fgets(buf, sizeof(buf), fp) != NULL) {
            buf[strcspn(buf, "\r\n")] = '\0';
            if (parse_known_currency(buf, out_curr, size)) {
                fclose(fp);
                return;
            }
        }
        fclose(fp);
    }
    snprintf(out_curr, size, "$");
}

static void save_currency(const char *curr) {
    FILE *fp = fopen(CURRENCY_FILE, "w");
    if (fp != NULL) {
        fprintf(fp, "%s\n", curr);
        fclose(fp);
    }
}

static int ask_confirmation_black_screen(const ActiveLanguage *lang, int color,
                                         int term_w, const char *action_text) {
    char buf[32];
    char plain[240];
    const char *bg = color ? BG_BLK : "";
    const char *q_prefix = msg(lang, MSG_CONF_PREFIX);
    const char *yn = msg(lang, MSG_CONF_YN);

    begin_black_screen(color);
    printf("%s\n\n", bg);

    snprintf(plain, sizeof(plain), "[CONFIRM] %s %s? %s ", q_prefix, action_text, yn);

    print_prompt_indent(term_w, (int)strlen(plain), bg);
    printf("%s%s[CONFIRM]%s %s %s? %s%s%s ",
           bg,
           col(color, YEL), col(color, RST),
           q_prefix, action_text,
           col(color, DIM), yn, col(color, RST));
    fflush(stdout);

    if (!read_line_trimmed(buf, sizeof(buf))) {
        end_black_screen(color);
        return 0;
    }

    end_black_screen(color);

    for (size_t i = 0; buf[i] != '\0'; i++) {
        if (!isspace((unsigned char)buf[i])) {
            char ch = (char)tolower((unsigned char)buf[i]);
            return (ch == 'y' || ch == 'o' || ch == 's');
        }
    }
    return 0;
}

static int ask_confirmation(const ActiveLanguage *lang, int color, int term_w, const char *action_text) {
    return ask_confirmation_black_screen(lang, color, term_w, action_text);
}

static void render_bar_frame(int color, int term_w, const char *label,
                             const char *bar_color, const char *bg,
                             int pct, int width, int is_final) {
    int filled = (pct * width) / 100;
    int vis_len = width + 17;
    int pad = (term_w - vis_len) / 2;
    if (pad < 0) {
        pad = 0;
    }

    printf("%s", bg);
    print_spaces(pad);
    printf("%s%-9s%s <%s",
           col(color, BOLD), label, col(color, RST),
           col(color, bar_color));
    for (int i = 0; i < width; i++) {
        if (i < filled) {
            printf("=");
        } else if (i == filled && !is_final) {
            printf(">");
        } else {
            printf("%s.%s%s", col(color, DIM), col(color, RST), col(color, bar_color));
        }
    }
    printf("%s> %s%3d%%%s%s\r",
           col(color, RST),
           col(color, BOLD), pct, col(color, RST),
           bg);
    fflush(stdout);
}

static void show_loading_bar(int color, int term_w, const char *label,
                             const char *bar_color, const char *bg, int step_delay_ms) {
    const int width = 26;
    const int steps = 13;

    printf("%s\n", bg);
    for (int step = 0; step <= steps; step++) {
        int pct = (step * 100) / steps;
        render_bar_frame(color, term_w, label, bar_color, bg, pct, width, step == steps);
        sleep_ms(step_delay_ms);
    }
    printf("%s\n", bg);
}

/* Returns 1 if a valid monthly/start balance is set, 0 if not set */
static int load_monthly_balance(double *out_balance) {
    FILE *fp = fopen(BALANCE_FILE, "r");
    if (fp == NULL) {
        return 0;
    }

    int active = 0;
    double val = 0.0;
    if (fscanf(fp, "%d %lf", &active, &val) == 2 && active == 1) {
        fclose(fp);
        *out_balance = val;
        return 1;
    }

    fclose(fp);
    return 0;
}

static int save_monthly_balance(int active, double balance) {
    FILE *fp = fopen(BALANCE_FILE, "w");
    if (fp == NULL) {
        return 0;
    }
    fprintf(fp, "%d %.2f\n", active ? 1 : 0, balance);
    fclose(fp);
    return 1;
}

static void clear_undo_snapshot(UndoSnapshot *snap) {
    if (snap == NULL) {
        return;
    }
    free(snap->csv_data);
    snap->csv_data = NULL;
    snap->csv_len = 0;
    snap->valid = 0;
    snap->has_balance = 0;
    snap->balance_val = 0.0;
}

static void capture_undo_snapshot(UndoSnapshot *snap) {
    FILE *fp = NULL;
    long sz = 0;
    char *buf = NULL;

    if (snap == NULL) {
        return;
    }
    clear_undo_snapshot(snap);

    snap->has_balance = load_monthly_balance(&snap->balance_val);

    fp = fopen(FILE_NAME, "rb");
    if (fp == NULL) {
        snap->csv_data = (char *)malloc(1);
        if (snap->csv_data != NULL) {
            snap->csv_data[0] = '\0';
            snap->csv_len = 0;
            snap->valid = 1;
        }
        return;
    }

    if (fseek(fp, 0, SEEK_END) == 0) {
        sz = ftell(fp);
        rewind(fp);
    }
    if (sz < 0) {
        sz = 0;
    }

    buf = (char *)malloc((size_t)sz + 1);
    if (buf != NULL) {
        size_t nread = (sz > 0) ? fread(buf, 1, (size_t)sz, fp) : 0;
        buf[nread] = '\0';
        snap->csv_data = buf;
        snap->csv_len = nread;
        snap->valid = 1;
    }
    fclose(fp);
}

static int restore_undo_snapshot(UndoSnapshot *snap) {
    FILE *fp = NULL;
    if (snap == NULL || !snap->valid || snap->csv_data == NULL) {
        return 0;
    }

    fp = fopen(FILE_NAME, "wb");
    if (fp == NULL) {
        return 0;
    }
    if (snap->csv_len > 0) {
        if (fwrite(snap->csv_data, 1, snap->csv_len, fp) != snap->csv_len) {
            fclose(fp);
            return 0;
        }
    }
    fclose(fp);

    if (snap->has_balance) {
        save_monthly_balance(1, snap->balance_val);
    }

    clear_undo_snapshot(snap);
    return 1;
}

/* Parses net weight field such as "1.50:kg", "250.00:g", "1.50" (defaults to kg), or "-" */
static void parse_net_weight_field(const char *raw_field, int *has_wt, double *wt_val, char *unit_out) {
    char buf[64];
    char lower_unit[16];
    snprintf(buf, sizeof(buf), "%s", raw_field);
    trim_whitespace(buf);

    *has_wt = 0;
    *wt_val = 0.0;
    snprintf(unit_out, 4, "kg");

    if (buf[0] == '\0' || strcmp(buf, "-") == 0) {
        return;
    }

    char *colon = strchr(buf, ':');
    if (colon != NULL) {
        *colon = '\0';
        char *u_str = colon + 1;
        trim_whitespace(u_str);
        to_lower_copy(u_str, lower_unit, sizeof(lower_unit));
        if (strcmp(lower_unit, "g") == 0) {
            snprintf(unit_out, 4, "g");
        } else {
            snprintf(unit_out, 4, "kg");
        }
    }

    trim_whitespace(buf);
    double w = atof(buf);
    if (w > 0.0) {
        *has_wt = 1;
        *wt_val = w;
    }
}

/* Parses:
 * - 7-column: date,description,mark,net_weight[:unit],elements,base_amount,tax_percent
 * - 6-column legacy: description,mark,net_weight[:unit],elements,base_amount,tax_percent
 * - 5-column legacy: description,mark,elements,base_amount,tax_percent
 * - 4-column legacy: description,elements,base_amount,tax_percent
 * - 3-column legacy: description,base_amount,tax_percent
 * - 2-column legacy: description,base_amount
 */
static int parse_expense_line(const char *raw_line, Expense *out) {
    char buf[MAX_LINE];
    snprintf(buf, sizeof(buf), "%s", raw_line);
    buf[strcspn(buf, "\r\n")] = '\0';

    if (buf[0] == '\0') {
        return 0;
    }

    int commas = 0;
    for (size_t i = 0; buf[i] != '\0'; i++) {
        if (buf[i] == ',') {
            commas++;
        }
    }

    out->has_net_weight = 0;
    out->net_weight = 0.0;
    snprintf(out->weight_unit, sizeof(out->weight_unit), "kg");
    get_today_dmy_date(out->date, sizeof(out->date));

    if (commas >= 6) {
        char *c6 = strrchr(buf, ',');
        if (c6 == NULL) return 0;
        *c6 = '\0';
        out->tax_percent = atof(c6 + 1);

        char *c5 = strrchr(buf, ',');
        if (c5 == NULL) return 0;
        *c5 = '\0';
        out->base_amount = atof(c5 + 1);

        char *c4 = strrchr(buf, ',');
        if (c4 == NULL) return 0;
        *c4 = '\0';
        int elems = atoi(c4 + 1);
        out->elements = (elems >= 1) ? elems : 1;

        char *c3 = strrchr(buf, ',');
        if (c3 == NULL) return 0;
        *c3 = '\0';
        parse_net_weight_field(c3 + 1, &out->has_net_weight, &out->net_weight, out->weight_unit);

        char *c2 = strrchr(buf, ',');
        if (c2 == NULL) return 0;
        *c2 = '\0';
        snprintf(out->mark, sizeof(out->mark), "%s", c2 + 1);
        trim_whitespace(out->mark);
        if (out->mark[0] == '\0') {
            snprintf(out->mark, sizeof(out->mark), "-");
        }

        char *c1 = strchr(buf, ',');
        if (c1 == NULL) return 0;
        *c1 = '\0';
        trim_whitespace(buf);
        parse_and_normalize_date_ex(buf, 1, out->date, sizeof(out->date));
        snprintf(out->description, sizeof(out->description), "%s", c1 + 1);
        trim_whitespace(out->description);
        return 1;
    }

    if (commas >= 5) {
        char *c5 = strrchr(buf, ',');
        if (c5 == NULL) return 0;
        *c5 = '\0';
        out->tax_percent = atof(c5 + 1);

        char *c4 = strrchr(buf, ',');
        if (c4 == NULL) return 0;
        *c4 = '\0';
        out->base_amount = atof(c4 + 1);

        char *c3 = strrchr(buf, ',');
        if (c3 == NULL) return 0;
        *c3 = '\0';
        int elems = atoi(c3 + 1);
        out->elements = (elems >= 1) ? elems : 1;

        char *c2 = strrchr(buf, ',');
        if (c2 == NULL) return 0;
        *c2 = '\0';
        parse_net_weight_field(c2 + 1, &out->has_net_weight, &out->net_weight, out->weight_unit);

        char *c1 = strrchr(buf, ',');
        if (c1 == NULL) return 0;
        *c1 = '\0';
        snprintf(out->mark, sizeof(out->mark), "%s", c1 + 1);
        trim_whitespace(out->mark);
        if (out->mark[0] == '\0') {
            snprintf(out->mark, sizeof(out->mark), "-");
        }

        snprintf(out->description, sizeof(out->description), "%s", buf);
        trim_whitespace(out->description);
        return 1;
    }

    char *last = strrchr(buf, ',');
    if (last == NULL) {
        return 0;
    }
    *last = '\0';
    double last_val = atof(last + 1);

    char *prev1 = strrchr(buf, ',');
    if (prev1 == NULL) {
        snprintf(out->description, sizeof(out->description), "%s", buf);
        snprintf(out->mark, sizeof(out->mark), "-");
        out->elements = 1;
        out->base_amount = last_val;
        out->tax_percent = 0.0;
        return 1;
    }
    *prev1 = '\0';
    double prev1_val = atof(prev1 + 1);

    char *prev2 = strrchr(buf, ',');
    if (prev2 != NULL) {
        *prev2 = '\0';
        int elems = atoi(prev2 + 1);
        out->elements = (elems >= 1) ? elems : 1;
        out->base_amount = prev1_val;
        out->tax_percent = last_val;

        char *prev3 = strrchr(buf, ',');
        if (prev3 != NULL) {
            *prev3 = '\0';
            snprintf(out->mark, sizeof(out->mark), "%s", prev3 + 1);
            trim_whitespace(out->mark);
            if (out->mark[0] == '\0') {
                snprintf(out->mark, sizeof(out->mark), "-");
            }
            snprintf(out->description, sizeof(out->description), "%s", buf);
        } else {
            snprintf(out->mark, sizeof(out->mark), "-");
            snprintf(out->description, sizeof(out->description), "%s", buf);
        }
    } else {
        snprintf(out->description, sizeof(out->description), "%s", buf);
        snprintf(out->mark, sizeof(out->mark), "-");
        out->elements = 1;
        out->base_amount = prev1_val;
        out->tax_percent = last_val;
    }

    return 1;
}

static void write_expense_csv_line(FILE *fp, const Expense *item) {
    char date_buf[MAX_DATE];
    const char *mark_field = (item->mark[0] != '\0') ? item->mark : "-";
    const char *unit_field = (strcmp(item->weight_unit, "g") == 0) ? "g" : "kg";

    if (parse_and_normalize_date_ex(item->date, 1, date_buf, sizeof(date_buf)) != 1) {
        get_today_dmy_date(date_buf, sizeof(date_buf));
    }

    if (item->has_net_weight && item->net_weight > 0.0) {
        fprintf(fp, "%s,%s,%s,%.2f:%s,%d,%.2f,%.2f\n",
                date_buf, item->description, mark_field,
                item->net_weight, unit_field,
                item->elements, item->base_amount, item->tax_percent);
    } else {
        fprintf(fp, "%s,%s,%s,-,%d,%.2f,%.2f\n",
                date_buf, item->description, mark_field,
                item->elements, item->base_amount, item->tax_percent);
    }
}

static int matches_expense_filter(const Expense *item, const ExpenseFilter *filter) {
    if (filter == NULL || filter->mode == FILTER_ALL) {
        return 1;
    }
    if (filter->mode == FILTER_WEIGHTED) {
        return item->has_net_weight && item->net_weight > 0.0;
    }
    if (filter->mode == FILTER_MONTH) {
        if (is_valid_iso_date(item->date)) {
            return strncmp(item->date, filter->token, 7) == 0;
        }
        if (is_valid_dmy_date(item->date) && strlen(filter->token) == 7 && filter->token[4] == '-') {
            char ym_from_dmy[8];
            snprintf(ym_from_dmy, sizeof(ym_from_dmy), "%c%c%c%c-%c%c",
                     item->date[6], item->date[7], item->date[8], item->date[9],
                     item->date[3], item->date[4]);
            return strcmp(ym_from_dmy, filter->token) == 0;
        }
        return 0;
    }
    if (filter->mode == FILTER_QUERY) {
        return contains_case_insensitive(item->description, filter->token) ||
               contains_case_insensitive(item->mark, filter->token) ||
               contains_case_insensitive(item->date, filter->token);
    }
    return 1;
}

static int get_expense_count(void) {
    FILE *fp = fopen(FILE_NAME, "r");
    if (fp == NULL) {
        return 0;
    }

    char line[MAX_LINE];
    int count = 0;
    while (fgets(line, MAX_LINE, fp) != NULL) {
        Expense item;
        if (parse_expense_line(line, &item)) {
            count++;
        }
    }

    fclose(fp);
    return count;
}

static int summary_report_exists(void) {
    FILE *fp = fopen(REPORT_FILE, "r");
    if (fp == NULL) {
        return 0;
    }
    fclose(fp);
    return 1;
}

static double get_current_spent(void) {
    FILE *fp = fopen(FILE_NAME, "r");
    if (fp == NULL) {
        return 0.0;
    }

    char line[MAX_LINE];
    double total_spent = 0.0;

    while (fgets(line, MAX_LINE, fp) != NULL) {
        Expense item;
        if (parse_expense_line(line, &item)) {
            double line_base = item.base_amount * (double)item.elements;
            double tax_value = line_base * (item.tax_percent / 100.0);
            total_spent += line_base + tax_value;
        }
    }

    fclose(fp);
    return total_spent;
}

static void export_summary_report(const ActiveLanguage *lang, int color, int term_w, const char *curr) {
    FILE *src = fopen(FILE_NAME, "r");
    FILE *dst = fopen(REPORT_FILE, "w");
    const char *bg = color ? BG_BLK : "";
    char status_msg[200];

    if (dst == NULL) {
        if (src != NULL) {
            fclose(src);
        }
        snprintf(status_msg, sizeof(status_msg), "%s %s.", msg(lang, MSG_FILE_WRITE_ERR), REPORT_FILE);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(status_msg), col(color, RED), status_msg, col(color, RST));
        sleep_ms(1100);
        return;
    }

    fprintf(dst, "============================================================\n");
    fprintf(dst, "%s (%s)\n", msg(lang, MSG_BANNER_TITLE), lang->label);
    fprintf(dst, "============================================================\n");

    double sum_base = 0.0;
    double sum_tax = 0.0;
    double sum_total = 0.0;
    double total_kg_equiv = 0.0;
    int total_elements = 0;
    int idx = 0;

    if (src != NULL) {
        char line[MAX_LINE];
        while (fgets(line, MAX_LINE, src) != NULL) {
            Expense item;
            if (parse_expense_line(line, &item)) {
                double line_base = item.base_amount * (double)item.elements;
                double tax_val = line_base * (item.tax_percent / 100.0);
                double row_tot = line_base + tax_val;
                idx++;
                total_elements += item.elements;
                sum_base += line_base;
                sum_tax += tax_val;
                sum_total += row_tot;

                if (item.has_net_weight) {
                    double kg = (strcmp(item.weight_unit, "g") == 0)
                                    ? (item.net_weight / 1000.0)
                                    : item.net_weight;
                    total_kg_equiv += kg;
                    fprintf(dst, "%2d. [%s] %s (%s) | %.2f %s | %d x %.2f %s | Tax %.1f%% | Total %.2f %s\n",
                            idx, item.date, item.description, item.mark,
                            item.net_weight, item.weight_unit,
                            item.elements, item.base_amount, curr,
                            item.tax_percent, row_tot, curr);
                } else {
                    fprintf(dst, "%2d. [%s] %s (%s) | - | %d x %.2f %s | Tax %.1f%% | Total %.2f %s\n",
                            idx, item.date, item.description, item.mark,
                            item.elements, item.base_amount, curr,
                            item.tax_percent, row_tot, curr);
                }
            }
        }
        fclose(src);
    }

    fprintf(dst, "------------------------------------------------------------\n");
    fprintf(dst, "Items: %d | Elements: %d | Normalized Weight: %.3f kg\n",
            idx, total_elements, total_kg_equiv);
    fprintf(dst, "%s: %.2f %s | %s: %.2f %s | Total: %.2f %s\n",
            msg(lang, MSG_BASE), sum_base, curr,
            msg(lang, MSG_TAX), sum_tax, curr,
            sum_total, curr);

    double bal = 0.0;
    if (load_monthly_balance(&bal)) {
        fprintf(dst, "%s: %.2f %s | %s: %.2f %s\n",
                msg(lang, MSG_BALANCE), bal, curr,
                msg(lang, MSG_REMAINING), bal - sum_total, curr);
    }

    fclose(dst);

    snprintf(status_msg, sizeof(status_msg), "[EXPORTED] Summary saved to %s.", REPORT_FILE);
    printf("%s\n", bg);
    print_centered(term_w, (int)strlen(status_msg), col(color, GRN), status_msg, col(color, RST));
    sleep_ms(1100);
}

static void delete_summary_report(const ActiveLanguage *lang, int color, int term_w) {
    const char *bg = color ? BG_BLK : "";
    char status_msg[200];

    if (!summary_report_exists()) {
        return;
    }

    if (!ask_confirmation(lang, color, term_w, msg(lang, MSG_ACTION_DEL_REPORT))) {
        const char *canc = msg(lang, MSG_CANCELLED);
        begin_black_screen(color);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(canc), col(color, YEL), canc, col(color, RST));
        sleep_ms(950);
        end_black_screen(color);
        return;
    }

    begin_black_screen(color);
    printf("%s\n", bg);
    if (remove(REPORT_FILE) == 0) {
        snprintf(status_msg, sizeof(status_msg), "%s", msg(lang, MSG_REPORT_DELETED));
        print_centered(term_w, (int)strlen(status_msg), col(color, GRN), status_msg, col(color, RST));
    } else {
        snprintf(status_msg, sizeof(status_msg), "%s", msg(lang, MSG_REPORT_DEL_ERR));
        print_centered(term_w, (int)strlen(status_msg), col(color, RED), status_msg, col(color, RST));
    }
    sleep_ms(1000);
    end_black_screen(color);
}

static void draw_budget_bar_line(int color, int term_w, const char *bg,
                                 const char *bar_col, int pct, int width, int is_max_or_over) {
    int filled = (pct * width) / 100;
    if (filled > width) {
        filled = width;
    }

    char bar_plain[128];
    snprintf(bar_plain, sizeof(bar_plain), "BUDGET <%.*s%.*s> %3d%%%s",
             filled, "==============================",
             width - filled, "..............................",
             pct, is_max_or_over ? "+" : "");

    int pad = (term_w - (int)strlen(bar_plain)) / 2;
    if (pad < 0) {
        pad = 0;
    }

    printf("\r%s", bg);
    print_spaces(pad);
    printf("%sBUDGET%s <%s", col(color, BOLD), col(color, RST), col(color, bar_col));
    for (int i = 0; i < width; i++) {
        if (i < filled) {
            printf("=");
        } else {
            printf("%s.%s%s", col(color, DIM), col(color, RST), col(color, bar_col));
        }
    }
    printf("%s> %s%s%3d%%%s%s",
           col(color, RST),
           col(color, BOLD), col(color, bar_col), pct,
           is_max_or_over ? "+" : "",
           col(color, RST));
    fflush(stdout);
}

/* Displays the budget bar on the expenses view screen */
static void show_budget_bar_in_view(const ActiveLanguage *lang, int color, int term_w,
                                   const char *curr, const char *bg, double spent_amount) {
    double budget = 0.0;
    if (!load_monthly_balance(&budget)) {
        return;
    }

    const int width = 30;
    double ratio = (budget > 0.0) ? (spent_amount / budget) : (spent_amount > 0.0 ? 1.0 : 0.0);
    int pct = (int)(ratio * 100.0 + (ratio >= 0.0 ? 0.5 : -0.5));
    if (pct < 0) {
        pct = 0;
    }

    int is_max_or_over = (spent_amount >= budget);
    const char *bar_col = GRN;
    if (is_max_or_over) {
        bar_col = RED;
    } else if (pct >= 75) {
        bar_col = YEL;
    }

    char title_plain[160];
    snprintf(title_plain, sizeof(title_plain), "[ %s BAR ]", msg(lang, MSG_BALANCE));

    char stats_plain[220];
    double remaining = budget - spent_amount;
    if (remaining < 0.0) {
        remaining = 0.0;
    }
    snprintf(stats_plain, sizeof(stats_plain),
             "%.2f %s / %.2f %s  |  %s: %.2f %s",
             spent_amount, curr, budget, curr,
             msg(lang, MSG_REMAINING), remaining, curr);

    printf("%s\n", bg);
    print_centered(term_w, (int)strlen(title_plain), col(color, BOLD), title_plain, col(color, RST));
    draw_budget_bar_line(color, term_w, bg, bar_col, pct, width, is_max_or_over);
    printf("%s\n", bg);
    print_centered(term_w, (int)strlen(stats_plain),
                   col(color, is_max_or_over ? RED : CYN),
                   stats_plain, col(color, RST));
    fflush(stdout);
}

/* Animates the user's budget fill bar slowly on the confirmation screen before any status message */
static void show_budget_bar_in_confirmation(const ActiveLanguage *lang, int color, int term_w,
                                           const char *curr, const char *bg, double spent_amount) {
    double budget = 0.0;
    if (!load_monthly_balance(&budget)) {
        return;
    }

    const int width = 30;
    double ratio = (budget > 0.0) ? (spent_amount / budget) : (spent_amount > 0.0 ? 1.0 : 0.0);
    int target_pct = (int)(ratio * 100.0 + (ratio >= 0.0 ? 0.5 : -0.5));
    if (target_pct < 0) {
        target_pct = 0;
    }

    int is_max_or_over = (spent_amount >= budget);
    const char *bar_col = GRN;
    if (is_max_or_over) {
        bar_col = RED;
    } else if (target_pct >= 75) {
        bar_col = YEL;
    }

    char title_plain[160];
    snprintf(title_plain, sizeof(title_plain), "[ %s BAR ]", msg(lang, MSG_BALANCE));

    char stats_plain[220];
    double remaining = budget - spent_amount;
    if (remaining < 0.0) {
        remaining = 0.0;
    }
    snprintf(stats_plain, sizeof(stats_plain),
             "%.2f %s / %.2f %s  |  %s: %.2f %s",
             spent_amount, curr, budget, curr,
             msg(lang, MSG_REMAINING), remaining, curr);

    printf("%s\n", bg);
    print_centered(term_w, (int)strlen(title_plain), col(color, BOLD), title_plain, col(color, RST));

    int step = (target_pct > 50) ? 2 : 1;
    if (target_pct == 0) {
        draw_budget_bar_line(color, term_w, bg, bar_col, 0, width, is_max_or_over);
        sleep_ms(500);
    } else {
        for (int p = 0; p <= target_pct; p += step) {
            draw_budget_bar_line(color, term_w, bg, bar_col, p, width, is_max_or_over);
            sleep_ms(65);
        }
        draw_budget_bar_line(color, term_w, bg, bar_col, target_pct, width, is_max_or_over);
        sleep_ms(500);
    }

    printf("%s\n", bg);
    print_centered(term_w, (int)strlen(stats_plain),
                   col(color, is_max_or_over ? RED : CYN),
                   stats_plain, col(color, RST));
    printf("%s\n", bg);
    sleep_ms(650);
    fflush(stdout);
}

static void show_intro_loading_bar(int color, int term_w, const char *bg) {
    const int width = 26;
    const char *label = "LOADING";
    const char *bar_color = CYN;
    const char *moment_txt = "just a moment";

    printf("%s\n", bg);

    for (int pct = 0; pct <= 50; pct++) {
        render_bar_frame(color, term_w, label, bar_color, bg, pct, width, 0);
        if (pct < 50) {
            sleep_ms(40);
        }
    }

    sleep_ms(2000);

    render_bar_frame(color, term_w, label, bar_color, bg, 80, width, 0);
    sleep_ms(1000);

    render_bar_frame(color, term_w, label, bar_color, bg, 99, width, 0);
    sleep_ms(2000);

    printf("%s\n", bg);
    char p_m[128], s_m[64];
    snprintf(p_m, sizeof(p_m), "%s%s", bg, col(color, DIM));
    snprintf(s_m, sizeof(s_m), "%s%s", col(color, RST), bg);
    print_centered(term_w, (int)strlen(moment_txt), p_m, moment_txt, s_m);
    fflush(stdout);
    sleep_ms(1500);

    printf("%s\033[1A\r", bg);
    render_bar_frame(color, term_w, label, bar_color, bg, 100, width, 1);
    printf("%s\n\n", bg);
}

static void show_exit_loading_bar(int color, int term_w, const char *bg) {
    const int width = 26;
    const char *label = "EXITING";
    const char *bar_color = MAG;

    printf("%s\n", bg);

    for (int pct = 0; pct <= 25; pct++) {
        render_bar_frame(color, term_w, label, bar_color, bg, pct, width, 0);
        if (pct < 25) {
            sleep_ms(90);
        }
    }

    for (int pct = 26; pct <= 90; pct++) {
        render_bar_frame(color, term_w, label, bar_color, bg, pct, width, 0);
        sleep_ms(18);
    }

    for (int pct = 91; pct <= 100; pct++) {
        render_bar_frame(color, term_w, label, bar_color, bg, pct, width, pct == 100);
        if (pct < 100) {
            sleep_ms(110);
        }
    }

    printf("%s\n", bg);
}

static void show_app_title_screen(int color, int term_w, const char *bg) {
    const char *app_name = "BUDGET LEDGER";
    const char *frame_top = "+===================================+";
    const char *frame_bot = "+===================================+";
    size_t name_len = strlen(app_name);
    int pad_top = (term_w - (int)strlen(frame_top)) / 2;
    if (pad_top < 0) {
        pad_top = 0;
    }

    printf("%s\n\n", bg);
    print_spaces(pad_top);
    printf("%s%s%s%s\n", bg, col(color, DIM), frame_top, col(color, RST));

    for (size_t i = 0; i <= name_len; i++) {
        char line_plain[96];
        snprintf(line_plain, sizeof(line_plain), "|  >>  %-*.*s  <<  |",
                 (int)name_len, (int)i, app_name);
        int pad = (term_w - (int)strlen(line_plain)) / 2;
        if (pad < 0) {
            pad = 0;
        }

        printf("\r%s", bg);
        print_spaces(pad);
        printf("%s%s|  %s>>%s  %s%s%-*.*s%s  %s<<%s  |%s%s",
               bg,
               col(color, DIM),
               col(color, CYN), col(color, DIM),
               col(color, BOLD), col(color, WHT),
               (int)name_len, (int)i, app_name,
               col(color, DIM),
               col(color, CYN), col(color, DIM),
               col(color, RST), bg);
        fflush(stdout);

        if (i < name_len) {
            sleep_ms(250);
        }
    }

    printf("%s\n", bg);
    print_spaces(pad_top);
    printf("%s%s%s%s\n", bg, col(color, DIM), frame_bot, col(color, RST));
    sleep_ms(250);
}

static void show_intro_screen(int color, int term_w) {
    const char *bg = color ? BG_BLK : "";
    const char *credit = "this project is realized by amine hamitouche and hassissi ghiles";
    const char *border = "--------------------------------------------------------------------";

    begin_black_screen(color);
    printf("%s\n", bg);

    char p1[256], s1[128];
    snprintf(p1, sizeof(p1), "%s%s", bg, col(color, DIM));
    snprintf(s1, sizeof(s1), "%s%s", col(color, RST), bg);
    print_centered(term_w, (int)strlen(border), p1, border, s1);

    char p2[256], s2[128];
    snprintf(p2, sizeof(p2), "%s%s%s", bg, col(color, BOLD), col(color, WHT));
    snprintf(s2, sizeof(s2), "%s%s", col(color, RST), bg);
    print_centered(term_w, (int)strlen(credit), p2, credit, s2);

    print_centered(term_w, (int)strlen(border), p1, border, s1);

    show_app_title_screen(color, term_w, bg);
    show_intro_loading_bar(color, term_w, bg);
    sleep_ms(200);

    end_black_screen(color);
}

static void show_language_screen(int color, int term_w, ActiveLanguage *lang) {
    const char *bg = color ? BG_BLK : "";
    ActiveLanguage current;
    load_language_setting(&current);

    const char *title = "choose app language (name or abbreviation only)";
    const char *o1 = "Espanol (es)    Italiano (it)";
    const char *o2 = "Francais (fr)   English (en)";
    const char *hint = "Enter language name or abbreviation (es, it, fr, en) or press Enter to keep current";
    const char *err_msg = "[ERROR] Invalid language. Enter a supported language name or abbreviation only.";
    char cur_line[160];
    snprintf(cur_line, sizeof(cur_line), "Current language: %s (%s)", current.label, current.code);
    const char *prompt = "Language: ";
    char buf[MAX_LANG];

    while (1) {
        begin_black_screen(color);
        printf("%s\n\n", bg);

        char p_t[256], s_t[128];
        snprintf(p_t, sizeof(p_t), "%s%s%s", bg, col(color, BOLD), col(color, YEL));
        snprintf(s_t, sizeof(s_t), "%s%s", col(color, RST), bg);
        print_centered(term_w, (int)strlen(title), p_t, title, s_t);

        char p_o[256], s_o[128];
        snprintf(p_o, sizeof(p_o), "%s%s", bg, col(color, WHT));
        snprintf(s_o, sizeof(s_o), "%s%s", col(color, RST), bg);
        print_centered(term_w, (int)strlen(o1), p_o, o1, s_o);
        print_centered(term_w, (int)strlen(o2), p_o, o2, s_o);

        char p_d[256], s_d[128];
        snprintf(p_d, sizeof(p_d), "%s%s", bg, col(color, DIM));
        snprintf(s_d, sizeof(s_d), "%s%s", col(color, RST), bg);
        print_centered(term_w, (int)strlen(hint), p_d, hint, s_d);
        print_centered(term_w, (int)strlen(cur_line), p_d, cur_line, s_d);

        printf("%s\n", bg);
        print_prompt_indent(term_w, (int)strlen(prompt) + 12, bg);
        printf("%s%s%s%s", bg, col(color, BOLD), col(color, CYN), prompt);
        printf("%s%s", col(color, RST), bg);
        fflush(stdout);

        if (!read_line_trimmed(buf, sizeof(buf)) || buf[0] == '\0') {
            *lang = current;
            save_language_setting(lang);
            break;
        }

        if (configure_language(lang, buf)) {
            save_language_setting(lang);
            break;
        }

        char p_e[256], s_e[128];
        snprintf(p_e, sizeof(p_e), "%s%s%s", bg, col(color, BOLD), col(color, RED));
        snprintf(s_e, sizeof(s_e), "%s%s", col(color, RST), bg);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(err_msg), p_e, err_msg, s_e);
        fflush(stdout);
        sleep_ms(1250);
    }

    end_black_screen(color);
}

static void show_currency_screen(const ActiveLanguage *lang, int color, int term_w,
                                 char *curr_out, size_t curr_size) {
    const char *bg = color ? BG_BLK : "";
    const char *question = msg(lang, MSG_CURR_Q);
    const char *hint = msg(lang, MSG_CURR_HINT);
    char current_curr[MAX_CURR];
    load_currency(current_curr, sizeof(current_curr));

    char cur_line[128];
    snprintf(cur_line, sizeof(cur_line), "%s: %s", msg(lang, MSG_CURR_CUR), current_curr);

    const char *prompt = msg(lang, MSG_CURR_PROMPT);
    const char *err_msg = msg(lang, MSG_CURR_ERR);
    char input_buf[MAX_CURR];

    while (1) {
        begin_black_screen(color);
        printf("%s\n\n", bg);

        char p_q[256], s_q[128];
        snprintf(p_q, sizeof(p_q), "%s%s%s", bg, col(color, BOLD), col(color, YEL));
        snprintf(s_q, sizeof(s_q), "%s%s", col(color, RST), bg);
        print_centered(term_w, (int)strlen(question), p_q, question, s_q);

        char p_h[256], s_h[128];
        snprintf(p_h, sizeof(p_h), "%s%s", bg, col(color, DIM));
        snprintf(s_h, sizeof(s_h), "%s%s", col(color, RST), bg);
        print_centered(term_w, (int)strlen(hint), p_h, hint, s_h);
        print_centered(term_w, (int)strlen(cur_line), p_h, cur_line, s_h);

        printf("%s\n", bg);
        print_prompt_indent(term_w, (int)strlen(prompt) + 6, bg);
        printf("%s%s%s%s", bg, col(color, BOLD), col(color, CYN), prompt);
        printf("%s%s", col(color, RST), bg);
        fflush(stdout);

        if (!read_line_trimmed(input_buf, sizeof(input_buf)) || input_buf[0] == '\0') {
            snprintf(curr_out, curr_size, "%s", current_curr);
            break;
        }

        if (parse_known_currency(input_buf, curr_out, curr_size)) {
            save_currency(curr_out);
            break;
        }

        char p_e[256], s_e[128];
        snprintf(p_e, sizeof(p_e), "%s%s%s", bg, col(color, BOLD), col(color, RED));
        snprintf(s_e, sizeof(s_e), "%s%s", col(color, RST), bg);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(err_msg), p_e, err_msg, s_e);
        fflush(stdout);
        sleep_ms(1250);
    }

    end_black_screen(color);
}

static void show_start_balance_screen(const ActiveLanguage *lang, int color, int term_w, const char *curr) {
    const char *bg = color ? BG_BLK : "";
    const char *question = msg(lang, MSG_BAL_Q);
    char prompt[128];
    snprintf(prompt, sizeof(prompt), "%s (%s): ", msg(lang, MSG_BAL_PROMPT), curr);

    double start_val = 0.0;

    while (1) {
        char line_buf[64];

        begin_black_screen(color);
        printf("%s\n\n", bg);

        char p_q[256], s_q[128];
        snprintf(p_q, sizeof(p_q), "%s%s%s", bg, col(color, BOLD), col(color, YEL));
        snprintf(s_q, sizeof(s_q), "%s%s", col(color, RST), bg);
        print_centered(term_w, (int)strlen(question), p_q, question, s_q);

        printf("%s\n", bg);
        print_prompt_indent(term_w, (int)strlen(prompt) + 10, bg);
        printf("%s%s%s%s", bg, col(color, BOLD), col(color, CYN), prompt);
        printf("%s%s", col(color, RST), bg);
        fflush(stdout);

        if (!read_line_trimmed(line_buf, sizeof(line_buf))) {
            continue;
        }

        if (line_buf[0] == '\0') {
            const char *err = msg(lang, MSG_BAL_REQ);
            char p_e[256], s_e[128];
            snprintf(p_e, sizeof(p_e), "%s%s%s", bg, col(color, BOLD), col(color, RED));
            snprintf(s_e, sizeof(s_e), "%s%s", col(color, RST), bg);
            printf("%s\n", bg);
            print_centered(term_w, (int)strlen(err), p_e, err, s_e);
            fflush(stdout);
            sleep_ms(1100);
            continue;
        }

        if (!parse_strict_double(line_buf, 0.0, 0, &start_val)) {
            const char *err = msg(lang, MSG_BAL_NONNEG);
            char p_e[256], s_e[128];
            snprintf(p_e, sizeof(p_e), "%s%s%s", bg, col(color, BOLD), col(color, RED));
            snprintf(s_e, sizeof(s_e), "%s%s", col(color, RST), bg);
            printf("%s\n", bg);
            print_centered(term_w, (int)strlen(err), p_e, err, s_e);
            fflush(stdout);
            sleep_ms(1100);
            continue;
        }

        break;
    }

    save_monthly_balance(1, start_val);
    end_black_screen(color);
}

static void show_exit_screen(const ActiveLanguage *lang, int color, int term_w) {
    const char *bg = color ? BG_BLK : "";
    const char *thanks = msg(lang, MSG_THANKS);
    const char *border = "------------------------------------------------------";

    begin_black_screen(color);
    printf("%s\n", bg);

    char p1[256], s1[128];
    snprintf(p1, sizeof(p1), "%s%s", bg, col(color, DIM));
    snprintf(s1, sizeof(s1), "%s%s", col(color, RST), bg);
    print_centered(term_w, (int)strlen(border), p1, border, s1);

    char p2[256], s2[128];
    snprintf(p2, sizeof(p2), "%s%s%s", bg, col(color, BOLD), col(color, WHT));
    snprintf(s2, sizeof(s2), "%s%s", col(color, RST), bg);
    print_centered(term_w, (int)strlen(thanks), p2, thanks, s2);

    print_centered(term_w, (int)strlen(border), p1, border, s1);

    show_exit_loading_bar(color, term_w, bg);
    sleep_ms(300);

    end_black_screen(color);
}

static void change_balance(const ActiveLanguage *lang, int color, int term_w,
                           const char *curr, const char *bg, UndoSnapshot *undo) {
    const char *hdr = msg(lang, MSG_BAL_HDR);
    char p_bal[128];
    char line_buf[64];
    double current_bal = 0.0;
    int has_bal = load_monthly_balance(&current_bal);

    snprintf(p_bal, sizeof(p_bal), "%s (%s): ", msg(lang, MSG_BAL_NEW), curr);

    printf("%s\n", bg);
    print_centered(term_w, (int)strlen(hdr), col(color, BLU), hdr, col(color, RST));

    if (has_bal) {
        char cur_msg[128];
        snprintf(cur_msg, sizeof(cur_msg), "%s: %.2f %s", msg(lang, MSG_BAL_CUR), current_bal, curr);
        print_centered(term_w, (int)strlen(cur_msg), col(color, DIM), cur_msg, col(color, RST));
    }

    print_prompt_indent(term_w, (int)strlen(p_bal), bg);
    printf("%s%s%s", col(color, CYN), p_bal, col(color, RST));
    fflush(stdout);

    double input_val = 0.0;
    if (!read_line_trimmed(line_buf, sizeof(line_buf)) ||
        !parse_strict_double(line_buf, 0.0, 0, &input_val)) {
        const char *err = msg(lang, MSG_BAL_NONNEG);
        print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
        return;
    }

    char confirm_msg[160];
    snprintf(confirm_msg, sizeof(confirm_msg), "%s %.2f %s", msg(lang, MSG_BAL_NEW), input_val, curr);

    if (!ask_confirmation(lang, color, term_w, confirm_msg)) {
        const char *canc = msg(lang, MSG_CANCELLED);
        begin_black_screen(color);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(canc), col(color, YEL), canc, col(color, RST));
        end_black_screen(color);
        return;
    }

    capture_undo_snapshot(undo);

    begin_black_screen(color);
    show_loading_bar(color, term_w, "UPDATING", GRN, bg, 55);

    if (!save_monthly_balance(1, input_val)) {
        const char *err = msg(lang, MSG_BAL_SAVE_ERR);
        print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
        end_black_screen(color);
        return;
    }

    char saved_msg[160];
    snprintf(saved_msg, sizeof(saved_msg), "%s %.2f %s.", msg(lang, MSG_BAL_CHANGED), input_val, curr);
    print_centered(term_w, (int)strlen(saved_msg), col(color, GRN), saved_msg, col(color, RST));
    end_black_screen(color);
}

static void print_banner(const ActiveLanguage *lang, int color, int term_w, const char *curr) {
    const char *line1 = "------------------------------------------------------------------------------";
    const char *line2 = msg(lang, MSG_BANNER_TITLE);
    char line3[200];
    snprintf(line3, sizeof(line3), "%s  |  %s: %s  |  %s",
             msg(lang, MSG_EDITION),
             msg(lang, MSG_CURRENCY_LBL), curr,
             lang->label);

    printf("\n");
    print_centered(term_w, (int)strlen(line1),
                   col(color, DIM), line1, col(color, RST));
    print_centered(term_w, (int)strlen(line2),
                   col(color, BOLD), line2, col(color, RST));
    print_centered(term_w, (int)strlen(line3),
                   col(color, DIM), line3, col(color, RST));
    print_centered(term_w, (int)strlen(line1),
                   col(color, DIM), line1, col(color, RST));
}

static void print_menu(const ActiveLanguage *lang, int color, int term_w,
                       int has_expenses, int has_report, int can_undo) {
    const char *hdr = msg(lang, MSG_MENU_HDR);
    const char *m1  = msg(lang, MSG_MENU_ADD);
    const char *m2  = msg(lang, MSG_MENU_VIEW);
    const char *m3  = msg(lang, MSG_MENU_DEL);
    const char *m4_edit = msg(lang, MSG_MENU_EDIT);
    const char *m_bal = has_expenses ? msg(lang, MSG_MENU_BAL_HAS) : msg(lang, MSG_MENU_BAL_NO);
    const char *m_exp = msg(lang, MSG_MENU_EXPORT);
    const char *m_del_rep = msg(lang, MSG_MENU_DEL_REPORT);
    const char *m_und = msg(lang, MSG_MENU_UNDO);
    const char *m_ext = has_expenses ? msg(lang, MSG_MENU_EXIT_HAS) : msg(lang, MSG_MENU_EXIT_NO);
    const char *div = "------------------------------------------------------------------------------";
    const char *prm = has_expenses ? msg(lang, MSG_CHOICE_6) : msg(lang, MSG_CHOICE_5);

    printf("\n");
    print_centered(term_w, (int)strlen(hdr), col(color, BOLD), hdr, col(color, RST));
    print_centered(term_w, (int)strlen(m1), col(color, GRN), m1, col(color, RST));
    print_centered(term_w, (int)strlen(m2), col(color, CYN), m2, col(color, RST));
    print_centered(term_w, (int)strlen(m3), col(color, YEL), m3, col(color, RST));
    if (has_expenses) {
        print_centered(term_w, (int)strlen(m4_edit), col(color, MAG), m4_edit, col(color, RST));
    }
    print_centered(term_w, (int)strlen(m_bal), col(color, BLU), m_bal, col(color, RST));
    print_centered(term_w, (int)strlen(m_exp), col(color, WHT), m_exp, col(color, RST));
    if (has_report) {
        print_centered(term_w, (int)strlen(m_del_rep), col(color, RED), m_del_rep, col(color, RST));
    }
    if (can_undo) {
        print_centered(term_w, (int)strlen(m_und), col(color, GRN), m_und, col(color, RST));
    }
    print_centered(term_w, (int)strlen(m_ext), col(color, WHT), m_ext, col(color, RST));
    print_centered(term_w, (int)strlen(div), col(color, DIM), div, col(color, RST));

    print_prompt_indent(term_w, (int)strlen(prm), "");
    printf("%s%s%s", col(color, BOLD), prm, col(color, RST));
    fflush(stdout);
}

static void print_summary_row_centered(int term_w, const char *col_prefix, const char *col_suffix,
                                       const char *label, const char *value) {
    char row_plain[160];
    snprintf(row_plain, sizeof(row_plain), "| %-24.24s | %36.36s |", label, value);
    print_centered(term_w, (int)strlen(row_plain), col_prefix, row_plain, col_suffix);
}

static int print_expenses_list_filtered(const ActiveLanguage *lang, int color, int term_w,
                                        const char *curr, const ExpenseFilter *filter) {
    FILE *fp = fopen(FILE_NAME, "r");
    if (fp == NULL) {
        const char *empty_msg = msg(lang, MSG_EMPTY_LIST);
        printf("\n");
        print_centered(term_w, (int)strlen(empty_msg), col(color, YEL), empty_msg, col(color, RST));
        return 0;
    }

    char line[MAX_LINE];
    double sum_base = 0.0;
    double sum_tax = 0.0;
    double sum_total = 0.0;
    double sum_kg = 0.0;
    double sum_g = 0.0;
    int has_kg = 0;
    int has_g = 0;
    int total_elements = 0;
    int count = 0;

    const char *tbl_border = "+----+------------+------------+----------+--------+------------+------------+------------+";
    const char *tbl_header = msg(lang, MSG_TBL_HDR);

    if (filter != NULL && filter->mode != FILTER_ALL) {
        char f_info[180];
        if (filter->mode == FILTER_WEIGHTED) {
            snprintf(f_info, sizeof(f_info), "[FILTER: Weighted items only (kg/g)]");
        } else if (filter->mode == FILTER_MONTH) {
            snprintf(f_info, sizeof(f_info), "[FILTER: Month %s]", filter->token);
        } else {
            snprintf(f_info, sizeof(f_info), "[FILTER: \"%s\"]", filter->token);
        }
        printf("\n");
        print_centered(term_w, (int)strlen(f_info), col(color, YEL), f_info, col(color, RST));
    } else {
        printf("\n");
    }

    print_centered(term_w, (int)strlen(tbl_border), col(color, DIM), tbl_border, col(color, RST));
    print_centered(term_w, (int)strlen(tbl_header), col(color, CYN), tbl_header, col(color, RST));
    print_centered(term_w, (int)strlen(tbl_border), col(color, DIM), tbl_border, col(color, RST));

    while (fgets(line, MAX_LINE, fp) != NULL) {
        Expense item;
        if (parse_expense_line(line, &item)) {
            if (!matches_expense_filter(&item, filter)) {
                continue;
            }
            double line_base = item.base_amount * (double)item.elements;
            double tax_value = line_base * (item.tax_percent / 100.0);
            double row_total = line_base + tax_value;
            char wt_cell[20], base_cell[32], tax_cell[32], tot_cell[32];
            char row_plain[220];

            count++;
            total_elements += item.elements;
            sum_base += line_base;
            sum_tax += tax_value;
            sum_total += row_total;

            if (item.has_net_weight && item.net_weight > 0.0) {
                if (strcmp(item.weight_unit, "g") == 0) {
                    has_g = 1;
                    sum_g += item.net_weight;
                    snprintf(wt_cell, sizeof(wt_cell), "%.0fg", item.net_weight);
                } else {
                    has_kg = 1;
                    sum_kg += item.net_weight;
                    snprintf(wt_cell, sizeof(wt_cell), "%.2fkg", item.net_weight);
                }
            } else {
                snprintf(wt_cell, sizeof(wt_cell), "-");
            }

            snprintf(base_cell, sizeof(base_cell), "%.2f %s", line_base, curr);
            snprintf(tax_cell, sizeof(tax_cell), "%.2f %s", tax_value, curr);
            snprintf(tot_cell, sizeof(tot_cell), "%.2f %s", row_total, curr);

            snprintf(row_plain, sizeof(row_plain),
                     "| %2d | %-10.10s | %-10.10s | %-8.8s | %6.6s | %10.10s | %10.10s | %10.10s |",
                     count, item.date, item.description, item.mark, wt_cell, base_cell, tax_cell, tot_cell);
            print_centered(term_w, (int)strlen(row_plain), col(color, WHT), row_plain, col(color, RST));
        }
    }
    fclose(fp);

    if (count == 0) {
        const char *none_msg = msg(lang, MSG_NO_VALID_RECS);
        print_centered(term_w, (int)strlen(none_msg), col(color, DIM), none_msg, col(color, RST));
    }

    print_centered(term_w, (int)strlen(tbl_border), col(color, DIM), tbl_border, col(color, RST));

    if (count > 0) {
        const char *sum_border = "+--------------------------+--------------------------------------+";
        const char *sum_hdr    = "| SUMMARY                  | VALUE                                |";
        char elem_val[40], base_val[48], tax_val_s[48], tot_val_s[48];

        printf("\n");
        print_centered(term_w, (int)strlen(sum_border), col(color, DIM), sum_border, col(color, RST));
        print_centered(term_w, (int)strlen(sum_hdr), col(color, CYN), sum_hdr, col(color, RST));
        print_centered(term_w, (int)strlen(sum_border), col(color, DIM), sum_border, col(color, RST));

        snprintf(elem_val, sizeof(elem_val), "%d", total_elements);
        print_summary_row_centered(term_w, col(color, GRN), col(color, RST),
                                   msg(lang, MSG_ELEMENTS), elem_val);

        if (has_kg || has_g) {
            char wt_val[64];
            if (has_kg && has_g) {
                snprintf(wt_val, sizeof(wt_val), "%.2f kg + %.1f g", sum_kg, sum_g);
            } else if (has_kg) {
                snprintf(wt_val, sizeof(wt_val), "%.2f kg", sum_kg);
            } else {
                snprintf(wt_val, sizeof(wt_val), "%.1f g", sum_g);
            }
            print_summary_row_centered(term_w, col(color, GRN), col(color, RST),
                                       msg(lang, MSG_NET_WT), wt_val);
        }

        snprintf(base_val, sizeof(base_val), "%.2f %s", sum_base, curr);
        print_summary_row_centered(term_w, col(color, GRN), col(color, RST),
                                   msg(lang, MSG_BASE), base_val);

        snprintf(tax_val_s, sizeof(tax_val_s), "%.2f %s", sum_tax, curr);
        print_summary_row_centered(term_w, col(color, GRN), col(color, RST),
                                   msg(lang, MSG_TAX), tax_val_s);

        snprintf(tot_val_s, sizeof(tot_val_s), "%.2f %s", sum_total, curr);
        print_summary_row_centered(term_w, col(color, GRN), col(color, RST),
                                   "Total", tot_val_s);

        double monthly_bal = 0.0;
        if (load_monthly_balance(&monthly_bal)) {
            double remaining = monthly_bal - sum_total;
            char bal_val[48], rem_val[48];
            const char *rem_col = col(color, remaining >= 0.0 ? CYN : RED);
            snprintf(bal_val, sizeof(bal_val), "%.2f %s", monthly_bal, curr);
            snprintf(rem_val, sizeof(rem_val), "%.2f %s", remaining, curr);
            print_summary_row_centered(term_w, rem_col, col(color, RST),
                                       msg(lang, MSG_BALANCE), bal_val);
            print_summary_row_centered(term_w, rem_col, col(color, RST),
                                       msg(lang, MSG_REMAINING), rem_val);
        }

        print_centered(term_w, (int)strlen(sum_border), col(color, DIM), sum_border, col(color, RST));
    }

    return count;
}

static int print_expenses_list(const ActiveLanguage *lang, int color, int term_w, const char *curr) {
    ExpenseFilter all_filter = { FILTER_ALL, "" };
    return print_expenses_list_filtered(lang, color, term_w, curr, &all_filter);
}

static void delete_expense(const ActiveLanguage *lang, int color, int term_w,
                           const char *curr, const char *bg, UndoSnapshot *undo);

static void view_expenses(const ActiveLanguage *lang, int color, int term_w,
                          const char *curr, UndoSnapshot *undo) {
    const char *bg = color ? BG_BLK : "";
    const char *hdr = msg(lang, MSG_LEDGER_HDR);
    const char *p_del = msg(lang, MSG_SELECT_DEL);
    const char *f_bar = "[F: Filter (all / text / YYYY-MM / wt)]  [0: Back]";
    ExpenseFilter filter = { FILTER_ALL, "" };

    while (1) {
        char cmd_buf[128];
        begin_black_screen(color);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(hdr), col(color, CYN), hdr, col(color, RST));

        int total_records = get_expense_count();
        if (total_records == 0) {
            print_expenses_list_filtered(lang, color, term_w, curr, &filter);
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        print_expenses_list_filtered(lang, color, term_w, curr, &filter);
        show_budget_bar_in_view(lang, color, term_w, curr, bg, get_current_spent());

        printf("\n");
        print_centered(term_w, (int)strlen(f_bar), col(color, DIM), f_bar, col(color, RST));
        print_prompt_indent(term_w, (int)strlen(p_del), bg);
        printf("%s%s%s", col(color, CYN), p_del, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(cmd_buf, sizeof(cmd_buf))) {
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        if (tolower((unsigned char)cmd_buf[0]) == 'f' &&
            (cmd_buf[1] == '\0' || isspace((unsigned char)cmd_buf[1]))) {
            char f_prompt[] = "Filter (enter=all, 'wt'=weighted, YYYY-MM, or keyword): ";
            char f_in[MAX_DESC];
            print_prompt_indent(term_w, (int)strlen(f_prompt), bg);
            printf("%s%s%s", col(color, YEL), f_prompt, col(color, RST));
            fflush(stdout);
            if (read_line_trimmed(f_in, sizeof(f_in))) {
                if (f_in[0] == '\0') {
                    filter.mode = FILTER_ALL;
                    filter.token[0] = '\0';
                } else if (strcmp(f_in, "wt") == 0 || strcmp(f_in, "WT") == 0) {
                    filter.mode = FILTER_WEIGHTED;
                    snprintf(filter.token, sizeof(filter.token), "wt");
                } else if (strlen(f_in) == 7 && isdigit((unsigned char)f_in[0]) &&
                           isdigit((unsigned char)f_in[1]) && isdigit((unsigned char)f_in[2]) &&
                           isdigit((unsigned char)f_in[3]) && f_in[4] == '-' &&
                           isdigit((unsigned char)f_in[5]) && isdigit((unsigned char)f_in[6])) {
                    filter.mode = FILTER_MONTH;
                    snprintf(filter.token, sizeof(filter.token), "%s", f_in);
                } else {
                    filter.mode = FILTER_QUERY;
                    snprintf(filter.token, sizeof(filter.token), "%s", f_in);
                }
            }
            continue;
        }

        int target = 0;
        if (!parse_strict_int(cmd_buf, 0, total_records, &target)) {
            if (parse_strict_int(cmd_buf, -1000000, 1000000, &target)) {
                char range_msg[128];
                snprintf(range_msg, sizeof(range_msg), "%s 1 %s %d.",
                         msg(lang, MSG_CHOOSE_BETWEEN), msg(lang, MSG_AND), total_records);
                print_centered(term_w, (int)strlen(range_msg), col(color, RED), range_msg, col(color, RST));
            } else {
                const char *err = msg(lang, MSG_INVALID_NUM);
                print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            }
            sleep_ms(950);
            continue;
        }

        if (target == 0) {
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        end_black_screen(color);

        char confirm_msg[96];
        snprintf(confirm_msg, sizeof(confirm_msg), "%s #%d", msg(lang, MSG_ACTION_DEL), target);

        if (!ask_confirmation_black_screen(lang, color, term_w, confirm_msg)) {
            const char *canc = msg(lang, MSG_CANCELLED);
            begin_black_screen(color);
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            print_centered(term_w, (int)strlen(canc), col(color, YEL), canc, col(color, RST));
            sleep_ms(950);
            end_black_screen(color);
            continue;
        }

        capture_undo_snapshot(undo);
        begin_black_screen(color);

        FILE *src = fopen(FILE_NAME, "r");
        if (src == NULL) {
            char err_msg[128];
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            snprintf(err_msg, sizeof(err_msg), "%s %s.", msg(lang, MSG_FILE_OPEN_ERR), FILE_NAME);
            print_centered(term_w, (int)strlen(err_msg), col(color, RED), err_msg, col(color, RST));
            sleep_ms(1000);
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        FILE *dst = fopen(TEMP_FILE, "w");
        if (dst == NULL) {
            const char *err = msg(lang, MSG_TEMP_FILE_ERR);
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            fclose(src);
            sleep_ms(1000);
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        char line[MAX_LINE];
        int current = 0;
        int deleted = 0;

        while (fgets(line, MAX_LINE, src) != NULL) {
            Expense tmp;
            if (parse_expense_line(line, &tmp)) {
                current++;
                if (current == target) {
                    deleted = 1;
                    continue;
                }
            }
            fputs(line, dst);
        }

        fclose(src);
        fclose(dst);

        if (!deleted) {
            char nf_msg[96];
            remove(TEMP_FILE);
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            snprintf(nf_msg, sizeof(nf_msg), "%s #%d.", msg(lang, MSG_ENTRY_NOT_FOUND), target);
            print_centered(term_w, (int)strlen(nf_msg), col(color, RED), nf_msg, col(color, RST));
            sleep_ms(950);
            end_black_screen(color);
            continue;
        }

        if (remove(FILE_NAME) != 0 || rename(TEMP_FILE, FILE_NAME) != 0) {
            char upd_msg[128];
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            snprintf(upd_msg, sizeof(upd_msg), "%s %s.", msg(lang, MSG_FILE_UPD_ERR), FILE_NAME);
            print_centered(term_w, (int)strlen(upd_msg), col(color, RED), upd_msg, col(color, RST));
            sleep_ms(1000);
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());

        char del_msg[96];
        snprintf(del_msg, sizeof(del_msg), "%s #%d.", msg(lang, MSG_DELETED_ENTRY), target);
        print_centered(term_w, (int)strlen(del_msg), col(color, GRN), del_msg, col(color, RST));
        sleep_ms(1000);
        end_black_screen(color);
    }
}

static void handle_balance_exceeded(const ActiveLanguage *lang, int color, int term_w,
                                    const char *curr, const char *bg,
                                    double exceeded_by, UndoSnapshot *undo) {
    const char *alert_title = "your balence have been exceeded";
    const char *opt1 = "1  [- DEL]   Delete an expense";
    const char *opt2 = "2  [$ BAL]   Change your balance";
    const char *opt3 = "3  [# VIEW]  View your expenses";
    const char *div = "------------------------------------------------------------------------------";
    const char *prm = "Choice (1-3): ";
    const char *inv = "[WARN] Invalid choice. Pick 1, 2, or 3.";

    char detail[160];
    snprintf(detail, sizeof(detail), "%s %.2f %s",
             msg(lang, MSG_ALERT_EXCEEDED), exceeded_by, curr);

    while (1) {
        char cmd_buf[32];
        int action = 0;

        begin_black_screen(color);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(div), col(color, DIM), div, col(color, RST));
        print_centered(term_w, (int)strlen(alert_title), col(color, BOLD), alert_title, col(color, RST));
        print_centered(term_w, (int)strlen(detail), col(color, RED), detail, col(color, RST));
        print_centered(term_w, (int)strlen(div), col(color, DIM), div, col(color, RST));
        print_centered(term_w, (int)strlen(opt1), col(color, YEL), opt1, col(color, RST));
        print_centered(term_w, (int)strlen(opt2), col(color, BLU), opt2, col(color, RST));
        print_centered(term_w, (int)strlen(opt3), col(color, CYN), opt3, col(color, RST));
        print_centered(term_w, (int)strlen(div), col(color, DIM), div, col(color, RST));

        print_prompt_indent(term_w, (int)strlen(prm), bg);
        printf("%s%s%s", col(color, BOLD), prm, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(cmd_buf, sizeof(cmd_buf)) ||
            !parse_strict_int(cmd_buf, 1, 3, &action)) {
            const char *err = msg(lang, MSG_ENTER_NUMBER);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            sleep_ms(950);
            continue;
        }

        if (action == 1) {
            end_black_screen(color);
            delete_expense(lang, color, term_w, curr, bg, undo);
            wait_for_return_to_menu(lang, color, term_w, bg);
            return;
        } else if (action == 2) {
            end_black_screen(color);
            begin_black_screen(color);
            change_balance(lang, color, term_w, curr, bg, undo);
            wait_for_return_to_menu(lang, color, term_w, bg);
            end_black_screen(color);
            return;
        } else if (action == 3) {
            end_black_screen(color);
            view_expenses(lang, color, term_w, curr, undo);
            wait_for_return_to_menu(lang, color, term_w, bg);
            end_black_screen(color);
            return;
        } else {
            print_centered(term_w, (int)strlen(inv), col(color, YEL), inv, col(color, RST));
            sleep_ms(950);
        }
    }
}

static int prompt_required_description(const ActiveLanguage *lang, int color, int term_w,
                                       const char *bg, const char *prompt_text,
                                       char *out_desc, size_t size) {
    char buf[MAX_DESC];
    while (1) {
        print_prompt_indent(term_w, (int)strlen(prompt_text), bg);
        printf("%s%s%s", col(color, CYN), prompt_text, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(buf, size)) {
            const char *err = msg(lang, MSG_STREAM_ERR);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            return 0;
        }

        if (buf[0] == '\0') {
            const char *warn = msg(lang, MSG_DESC_BLANK);
            print_centered(term_w, (int)strlen(warn), col(color, YEL), warn, col(color, RST));
            continue;
        }

        sanitize_no_commas(buf);
        snprintf(out_desc, size, "%s", buf);
        return 1;
    }
}

/* Prompts for a date; if blank, writes today's DD/MM/YYYY date; normalizes valid
 * non-future formats to DD/MM/YYYY and rejects future dates.
 */
static int prompt_optional_dmy_date(const ActiveLanguage *lang, int color, int term_w,
                                    const char *bg, const char *prompt_text,
                                    char *out_date, size_t size) {
    char buf[32];
    const char *err_fmt = msg(lang, MSG_DATE_INVALID);
    const char *err_fut = msg(lang, MSG_DATE_FUTURE);

    while (1) {
        print_prompt_indent(term_w, (int)strlen(prompt_text), bg);
        printf("%s%s%s", col(color, CYN), prompt_text, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(buf, sizeof(buf))) {
            const char *s_err = msg(lang, MSG_STREAM_ERR);
            print_centered(term_w, (int)strlen(s_err), col(color, RED), s_err, col(color, RST));
            return 0;
        }

        if (buf[0] == '\0') {
            get_today_dmy_date(out_date, size);
            return 1;
        }

        int status = parse_and_normalize_date_ex(buf, 0, out_date, size);
        if (status == 1) {
            return 1;
        }
        if (status == -1) {
            print_centered(term_w, (int)strlen(err_fut), col(color, RED), err_fut, col(color, RST));
            continue;
        }

        print_centered(term_w, (int)strlen(err_fmt), col(color, RED), err_fmt, col(color, RST));
    }
}

static int prompt_optional_mark(const ActiveLanguage *lang, int color, int term_w,
                                const char *bg, const char *prompt_text,
                                char *out_mark, size_t size) {
    char buf[MAX_MARK];
    while (1) {
        print_prompt_indent(term_w, (int)strlen(prompt_text), bg);
        printf("%s%s%s", col(color, CYN), prompt_text, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(buf, sizeof(buf))) {
            const char *err = msg(lang, MSG_STREAM_ERR);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            return 0;
        }
        sanitize_no_commas(buf);

        if (buf[0] == '\0') {
            snprintf(out_mark, size, "-");
            return 1;
        }

        if (!is_letters_only(buf)) {
            const char *err = msg(lang, MSG_MARK_ONLY_LETTERS);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            continue;
        }

        snprintf(out_mark, size, "%s", buf);
        return 1;
    }
}

static int prompt_optional_net_weight(const ActiveLanguage *lang, int color, int term_w,
                                      const char *bg, const char *prompt_text,
                                      int *out_has_weight, double *out_weight,
                                      char *out_unit, size_t unit_size) {
    char buf[64];
    const char *p_unit = msg(lang, MSG_WT_UNIT_PROMPT);

    while (1) {
        double val = 0.0;
        print_prompt_indent(term_w, (int)strlen(prompt_text), bg);
        printf("%s%s%s", col(color, CYN), prompt_text, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(buf, sizeof(buf))) {
            const char *err = msg(lang, MSG_STREAM_ERR);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            return 0;
        }

        if (buf[0] == '\0') {
            *out_has_weight = 0;
            *out_weight = 0.0;
            snprintf(out_unit, unit_size, "kg");
            return 1;
        }

        if (!parse_strict_double(buf, 0.0, 1, &val)) {
            const char *err = msg(lang, MSG_WT_POS_ERR);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            continue;
        }

        while (1) {
            char u_buf[16];
            char u_lower[16];
            print_prompt_indent(term_w, (int)strlen(p_unit), bg);
            printf("%s%s%s", col(color, CYN), p_unit, col(color, RST));
            fflush(stdout);

            if (!read_line_trimmed(u_buf, sizeof(u_buf))) {
                const char *err = msg(lang, MSG_STREAM_ERR);
                print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
                return 0;
            }

            if (u_buf[0] == '\0') {
                snprintf(out_unit, unit_size, "kg");
                break;
            }

            to_lower_copy(u_buf, u_lower, sizeof(u_lower));
            if (strcmp(u_lower, "kg") == 0) {
                snprintf(out_unit, unit_size, "kg");
                break;
            }
            if (strcmp(u_lower, "g") == 0) {
                snprintf(out_unit, unit_size, "g");
                break;
            }

            const char *err = msg(lang, MSG_WT_UNIT_ERR);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
        }

        *out_has_weight = 1;
        *out_weight = val;
        return 1;
    }
}

static int prompt_positive_int(const ActiveLanguage *lang, int color, int term_w,
                               const char *bg, const char *prompt_text,
                               const char *err_msg, int *out_val) {
    char buf[64];
    while (1) {
        print_prompt_indent(term_w, (int)strlen(prompt_text), bg);
        printf("%s%s%s", col(color, CYN), prompt_text, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(buf, sizeof(buf))) {
            const char *err = msg(lang, MSG_STREAM_ERR);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            return 0;
        }

        if (parse_strict_int(buf, 1, 1000000000, out_val)) {
            return 1;
        }

        print_centered(term_w, (int)strlen(err_msg), col(color, RED), err_msg, col(color, RST));
    }
}

static int prompt_nonneg_double(const ActiveLanguage *lang, int color, int term_w,
                                  const char *bg, const char *prompt_text,
                                  const char *err_msg, double *out_val) {
    char buf[64];
    while (1) {
        print_prompt_indent(term_w, (int)strlen(prompt_text), bg);
        printf("%s%s%s", col(color, CYN), prompt_text, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(buf, sizeof(buf))) {
            const char *err = msg(lang, MSG_STREAM_ERR);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            return 0;
        }

        if (parse_strict_double(buf, 0.0, 0, out_val)) {
            return 1;
        }

        print_centered(term_w, (int)strlen(err_msg), col(color, RED), err_msg, col(color, RST));
    }
}

static void add_expense(const ActiveLanguage *lang, int color, int term_w,
                        const char *curr, const char *bg, UndoSnapshot *undo) {
    Expense item;
    const char *hdr = msg(lang, MSG_ADD_HDR);
    const char *p_desc = msg(lang, MSG_DESC_PROMPT);
    const char *p_date = msg(lang, MSG_DATE_PROMPT);
    const char *p_mark = msg(lang, MSG_MARK_PROMPT);
    const char *p_wt   = msg(lang, MSG_WT_PROMPT);
    const char *p_elem = msg(lang, MSG_ELEM_PROMPT);
    char p_base[128];
    snprintf(p_base, sizeof(p_base), "%s (%s): ", msg(lang, MSG_BASE_PROMPT), curr);
    const char *p_tax  = msg(lang, MSG_TAX_PROMPT);

    get_today_dmy_date(item.date, sizeof(item.date));

    printf("%s\n", bg);
    print_centered(term_w, (int)strlen(hdr), col(color, BOLD), hdr, col(color, RST));

    if (!prompt_required_description(lang, color, term_w, bg, p_desc,
                                     item.description, sizeof(item.description))) {
        return;
    }

    if (!prompt_optional_dmy_date(lang, color, term_w, bg, p_date,
                                  item.date, sizeof(item.date))) {
        return;
    }

    if (!prompt_optional_mark(lang, color, term_w, bg, p_mark, item.mark, sizeof(item.mark))) {
        return;
    }

    if (!prompt_optional_net_weight(lang, color, term_w, bg, p_wt,
                                    &item.has_net_weight, &item.net_weight,
                                    item.weight_unit, sizeof(item.weight_unit))) {
        return;
    }

    if (!prompt_positive_int(lang, color, term_w, bg, p_elem,
                             msg(lang, MSG_ELEM_ERR), &item.elements)) {
        return;
    }

    if (!prompt_nonneg_double(lang, color, term_w, bg, p_base,
                              msg(lang, MSG_BAL_NONNEG), &item.base_amount)) {
        return;
    }

    if (!prompt_nonneg_double(lang, color, term_w, bg, p_tax,
                              msg(lang, MSG_TAX_ERR), &item.tax_percent)) {
        return;
    }

    double line_base = item.base_amount * (double)item.elements;
    double tax_value = line_base * (item.tax_percent / 100.0);
    double total_with_tax = line_base + tax_value;
    double spent_before = get_current_spent();
    double projected_spent = spent_before + total_with_tax;

    char prev_d[160], prev_m[160], prev_w[160], prev0[160], prev1[160], prev2[160], prev3[160];
    snprintf(prev_d, sizeof(prev_d), "%s : %s", msg(lang, MSG_DATE_LBL), item.date);
    if (strcmp(item.mark, "-") != 0) {
        snprintf(prev_m, sizeof(prev_m), "%s : %s", msg(lang, MSG_MARK_LBL), item.mark);
    } else {
        snprintf(prev_m, sizeof(prev_m), "%s : %s", msg(lang, MSG_MARK_LBL), msg(lang, MSG_SKIPPED_EDIT));
    }
    if (item.has_net_weight) {
        snprintf(prev_w, sizeof(prev_w), "%s : %.2f %s",
                 msg(lang, MSG_NET_WT_LBL), item.net_weight, item.weight_unit);
    } else {
        snprintf(prev_w, sizeof(prev_w), "%s : %s",
                 msg(lang, MSG_NET_WT_LBL), msg(lang, MSG_SKIPPED_EDIT));
    }
    snprintf(prev0, sizeof(prev0), "%s : %d x %.2f %s",
             msg(lang, MSG_ELEMENTS), item.elements, item.base_amount, curr);
    snprintf(prev1, sizeof(prev1), "%s : %.2f %s",
             msg(lang, MSG_BASE_TOTAL_LBL), line_base, curr);
    snprintf(prev2, sizeof(prev2), "%s (%.1f%%) : %.2f %s",
             msg(lang, MSG_TAX), item.tax_percent, tax_value, curr);
    snprintf(prev3, sizeof(prev3), "%s : %.2f %s",
             msg(lang, MSG_TOTAL_DUE_LBL), total_with_tax, curr);

    const char *prev_hdr = msg(lang, MSG_PREVIEW_HDR);
    printf("\n");
    print_centered(term_w, (int)strlen(prev_hdr), col(color, BOLD), prev_hdr, col(color, RST));
    print_centered(term_w, (int)strlen(prev_d), col(color, DIM), prev_d, col(color, RST));
    print_centered(term_w, (int)strlen(prev_m), col(color, MAG), prev_m, col(color, RST));
    print_centered(term_w, (int)strlen(prev_w), col(color, DIM), prev_w, col(color, RST));
    print_centered(term_w, (int)strlen(prev0), col(color, CYN), prev0, col(color, RST));
    print_centered(term_w, (int)strlen(prev1), col(color, WHT), prev1, col(color, RST));
    print_centered(term_w, (int)strlen(prev2), col(color, YEL), prev2, col(color, RST));
    print_centered(term_w, (int)strlen(prev3), col(color, GRN), prev3, col(color, RST));

    char confirm_msg[MAX_DESC + MAX_MARK + 128];
    snprintf(confirm_msg, sizeof(confirm_msg),
             "%s \"%s\" [%s] (%d elem, Total %.2f %s)",
             msg(lang, MSG_ACTION_ADD),
             item.description, item.mark, item.elements, total_with_tax, curr);

    if (!ask_confirmation(lang, color, term_w, confirm_msg)) {
        const char *canc = msg(lang, MSG_CANCELLED);
        begin_black_screen(color);
        show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, spent_before);
        print_centered(term_w, (int)strlen(canc), col(color, YEL), canc, col(color, RST));
        sleep_ms(950);
        end_black_screen(color);
        return;
    }

    capture_undo_snapshot(undo);
    begin_black_screen(color);

    FILE *fp = fopen(FILE_NAME, "a");
    if (fp == NULL) {
        char err_msg[128];
        show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, spent_before);
        snprintf(err_msg, sizeof(err_msg), "%s %s.", msg(lang, MSG_FILE_WRITE_ERR), FILE_NAME);
        print_centered(term_w, (int)strlen(err_msg), col(color, RED), err_msg, col(color, RST));
        sleep_ms(1000);
        end_black_screen(color);
        return;
    }

    write_expense_csv_line(fp, &item);
    fclose(fp);

    double spent_after = get_current_spent();
    show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, spent_after);

    double current_bal = 0.0;
    if (load_monthly_balance(&current_bal) && (spent_after > current_bal || projected_spent > current_bal)) {
        double exceeded_by = (spent_after > current_bal)
                                 ? (spent_after - current_bal)
                                 : (projected_spent - current_bal);
        const char *redir = msg(lang, MSG_ALERT_REDIRECT);
        print_centered(term_w, (int)strlen(redir), col(color, BOLD), redir, col(color, RST));
        sleep_ms(1100);
        handle_balance_exceeded(lang, color, term_w, curr, bg, exceeded_by, undo);
        return;
    }

    char saved_msg[MAX_DESC + MAX_MARK + 160];
    snprintf(saved_msg, sizeof(saved_msg),
             "%s \"%s\" [%s] (%d elem) - Total %.2f %s.",
             msg(lang, MSG_SAVED_ADDED),
             item.description, item.mark, item.elements, total_with_tax, curr);
    print_centered(term_w, (int)strlen(saved_msg), col(color, GRN), saved_msg, col(color, RST));
    sleep_ms(1050);
    end_black_screen(color);
}

static void edit_expense(const ActiveLanguage *lang, int color, int term_w,
                         const char *curr, const char *bg, UndoSnapshot *undo) {
    const char *hdr = msg(lang, MSG_EDIT_HDR);
    const char *p_sel = msg(lang, MSG_SELECT_EDIT);
    char cmd_buf[64];

    printf("%s\n", bg);
    print_centered(term_w, (int)strlen(hdr), col(color, MAG), hdr, col(color, RST));

    int count = print_expenses_list(lang, color, term_w, curr);
    if (count == 0) {
        return;
    }

    int target = 0;
    printf("\n");
    print_prompt_indent(term_w, (int)strlen(p_sel), bg);
    printf("%s%s%s", col(color, CYN), p_sel, col(color, RST));
    fflush(stdout);

    if (!read_line_trimmed(cmd_buf, sizeof(cmd_buf))) {
        return;
    }

    if (!parse_strict_int(cmd_buf, 0, count, &target)) {
        if (parse_strict_int(cmd_buf, -1000000, 1000000, &target)) {
            char range_msg[128];
            snprintf(range_msg, sizeof(range_msg), "%s 1 %s %d.",
                     msg(lang, MSG_CHOOSE_BETWEEN), msg(lang, MSG_AND), count);
            print_centered(term_w, (int)strlen(range_msg), col(color, RED), range_msg, col(color, RST));
        } else {
            const char *err = msg(lang, MSG_INVALID_NUM);
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
        }
        return;
    }

    if (target == 0) {
        const char *canc = msg(lang, MSG_CANCELLED);
        print_centered(term_w, (int)strlen(canc), col(color, YEL), canc, col(color, RST));
        return;
    }

    Expense updated;
    get_today_dmy_date(updated.date, sizeof(updated.date));

    const char *p_desc = msg(lang, MSG_EDIT_DESC_PROMPT);
    const char *p_date = msg(lang, MSG_EDIT_DATE_PROMPT);
    const char *p_mark = msg(lang, MSG_EDIT_MARK_PROMPT);
    const char *p_wt   = msg(lang, MSG_EDIT_WT_PROMPT);
    const char *p_elem = msg(lang, MSG_EDIT_ELEM_PROMPT);
    char p_base[128];
    snprintf(p_base, sizeof(p_base), "%s (%s): ", msg(lang, MSG_EDIT_BASE_PROMPT), curr);
    const char *p_tax  = msg(lang, MSG_EDIT_TAX_PROMPT);

    if (!prompt_required_description(lang, color, term_w, bg, p_desc,
                                     updated.description, sizeof(updated.description))) {
        return;
    }

    if (!prompt_optional_dmy_date(lang, color, term_w, bg, p_date,
                                  updated.date, sizeof(updated.date))) {
        return;
    }

    if (!prompt_optional_mark(lang, color, term_w, bg, p_mark, updated.mark, sizeof(updated.mark))) {
        return;
    }

    if (!prompt_optional_net_weight(lang, color, term_w, bg, p_wt,
                                    &updated.has_net_weight, &updated.net_weight,
                                    updated.weight_unit, sizeof(updated.weight_unit))) {
        return;
    }

    if (!prompt_positive_int(lang, color, term_w, bg, p_elem,
                             msg(lang, MSG_ELEM_ERR), &updated.elements)) {
        return;
    }

    if (!prompt_nonneg_double(lang, color, term_w, bg, p_base,
                              msg(lang, MSG_BAL_NONNEG), &updated.base_amount)) {
        return;
    }

    if (!prompt_nonneg_double(lang, color, term_w, bg, p_tax,
                              msg(lang, MSG_TAX_ERR), &updated.tax_percent)) {
        return;
    }

    double line_base = updated.base_amount * (double)updated.elements;
    double tax_value = line_base * (updated.tax_percent / 100.0);
    double total_with_tax = line_base + tax_value;

    char confirm_msg[MAX_DESC + MAX_MARK + 128];
    snprintf(confirm_msg, sizeof(confirm_msg),
             "%s #%d \"%s\" [%s] (%d elem, Total %.2f %s)",
             msg(lang, MSG_ACTION_SAVE),
             target, updated.description, updated.mark, updated.elements, total_with_tax, curr);

    if (!ask_confirmation(lang, color, term_w, confirm_msg)) {
        const char *canc = msg(lang, MSG_CANCELLED);
        begin_black_screen(color);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(canc), col(color, YEL), canc, col(color, RST));
        end_black_screen(color);
        return;
    }

    capture_undo_snapshot(undo);
    begin_black_screen(color);
    show_loading_bar(color, term_w, "UPDATING", MAG, bg, 55);

    FILE *src = fopen(FILE_NAME, "r");
    if (src == NULL) {
        char err_msg[128];
        snprintf(err_msg, sizeof(err_msg), "%s %s.", msg(lang, MSG_FILE_OPEN_ERR), FILE_NAME);
        print_centered(term_w, (int)strlen(err_msg), col(color, RED), err_msg, col(color, RST));
        end_black_screen(color);
        return;
    }

    FILE *dst = fopen(TEMP_FILE, "w");
    if (dst == NULL) {
        const char *err = msg(lang, MSG_TEMP_FILE_ERR);
        print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
        fclose(src);
        end_black_screen(color);
        return;
    }

    char line[MAX_LINE];
    int current = 0;
    int edited = 0;

    while (fgets(line, MAX_LINE, src) != NULL) {
        Expense tmp;
        if (parse_expense_line(line, &tmp)) {
            current++;
            if (current == target) {
                write_expense_csv_line(dst, &updated);
                edited = 1;
                continue;
            }
        }
        fputs(line, dst);
    }

    fclose(src);
    fclose(dst);

    if (!edited) {
        char nf_msg[96];
        remove(TEMP_FILE);
        snprintf(nf_msg, sizeof(nf_msg), "%s #%d.", msg(lang, MSG_ENTRY_NOT_FOUND), target);
        print_centered(term_w, (int)strlen(nf_msg), col(color, RED), nf_msg, col(color, RST));
        end_black_screen(color);
        return;
    }

    if (remove(FILE_NAME) != 0 || rename(TEMP_FILE, FILE_NAME) != 0) {
        char upd_msg[128];
        snprintf(upd_msg, sizeof(upd_msg), "%s %s.", msg(lang, MSG_FILE_UPD_ERR), FILE_NAME);
        print_centered(term_w, (int)strlen(upd_msg), col(color, RED), upd_msg, col(color, RST));
        end_black_screen(color);
        return;
    }

    double current_bal = 0.0;
    if (load_monthly_balance(&current_bal)) {
        double spent_after = get_current_spent();
        if (spent_after > current_bal) {
            double exceeded_by = spent_after - current_bal;
            handle_balance_exceeded(lang, color, term_w, curr, bg, exceeded_by, undo);
            return;
        }
    }

    char ed_msg[128];
    snprintf(ed_msg, sizeof(ed_msg), "%s #%d.", msg(lang, MSG_EDITED_ENTRY), target);
    print_centered(term_w, (int)strlen(ed_msg), col(color, GRN), ed_msg, col(color, RST));
    end_black_screen(color);
}

static void delete_expense(const ActiveLanguage *lang, int color, int term_w,
                           const char *curr, const char *bg, UndoSnapshot *undo) {
    const char *hdr = msg(lang, MSG_DEL_HDR);
    const char *p_del = msg(lang, MSG_SELECT_DEL);

    while (1) {
        char cmd_buf[64];
        begin_black_screen(color);
        printf("%s\n", bg);
        print_centered(term_w, (int)strlen(hdr), col(color, YEL), hdr, col(color, RST));

        int count = print_expenses_list(lang, color, term_w, curr);
        if (count == 0) {
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        int target = 0;
        printf("\n");
        print_prompt_indent(term_w, (int)strlen(p_del), bg);
        printf("%s%s%s", col(color, CYN), p_del, col(color, RST));
        fflush(stdout);

        if (!read_line_trimmed(cmd_buf, sizeof(cmd_buf))) {
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        if (!parse_strict_int(cmd_buf, 0, count, &target)) {
            if (parse_strict_int(cmd_buf, -1000000, 1000000, &target)) {
                char range_msg[128];
                snprintf(range_msg, sizeof(range_msg), "%s 1 %s %d.",
                         msg(lang, MSG_CHOOSE_BETWEEN), msg(lang, MSG_AND), count);
                print_centered(term_w, (int)strlen(range_msg), col(color, RED), range_msg, col(color, RST));
            } else {
                const char *err = msg(lang, MSG_INVALID_NUM);
                print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            }
            sleep_ms(950);
            continue;
        }

        if (target == 0) {
            const char *canc = msg(lang, MSG_CANCELLED);
            end_black_screen(color);
            begin_black_screen(color);
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            print_centered(term_w, (int)strlen(canc), col(color, YEL), canc, col(color, RST));
            return;
        }

        end_black_screen(color);

        char confirm_msg[96];
        snprintf(confirm_msg, sizeof(confirm_msg), "%s #%d", msg(lang, MSG_ACTION_DEL), target);

        if (!ask_confirmation_black_screen(lang, color, term_w, confirm_msg)) {
            const char *canc = msg(lang, MSG_CANCELLED);
            begin_black_screen(color);
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            print_centered(term_w, (int)strlen(canc), col(color, YEL), canc, col(color, RST));
            sleep_ms(950);
            end_black_screen(color);
            continue;
        }

        capture_undo_snapshot(undo);
        begin_black_screen(color);

        FILE *src = fopen(FILE_NAME, "r");
        if (src == NULL) {
            char err_msg[128];
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            snprintf(err_msg, sizeof(err_msg), "%s %s.", msg(lang, MSG_FILE_OPEN_ERR), FILE_NAME);
            print_centered(term_w, (int)strlen(err_msg), col(color, RED), err_msg, col(color, RST));
            sleep_ms(1000);
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        FILE *dst = fopen(TEMP_FILE, "w");
        if (dst == NULL) {
            const char *err = msg(lang, MSG_TEMP_FILE_ERR);
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            fclose(src);
            sleep_ms(1000);
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        char line[MAX_LINE];
        int current = 0;
        int deleted = 0;

        while (fgets(line, MAX_LINE, src) != NULL) {
            Expense tmp;
            if (parse_expense_line(line, &tmp)) {
                current++;
                if (current == target) {
                    deleted = 1;
                    continue;
                }
            }
            fputs(line, dst);
        }

        fclose(src);
        fclose(dst);

        if (!deleted) {
            char nf_msg[96];
            remove(TEMP_FILE);
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            snprintf(nf_msg, sizeof(nf_msg), "%s #%d.", msg(lang, MSG_ENTRY_NOT_FOUND), target);
            print_centered(term_w, (int)strlen(nf_msg), col(color, RED), nf_msg, col(color, RST));
            sleep_ms(950);
            end_black_screen(color);
            continue;
        }

        if (remove(FILE_NAME) != 0 || rename(TEMP_FILE, FILE_NAME) != 0) {
            char upd_msg[128];
            show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());
            snprintf(upd_msg, sizeof(upd_msg), "%s %s.", msg(lang, MSG_FILE_UPD_ERR), FILE_NAME);
            print_centered(term_w, (int)strlen(upd_msg), col(color, RED), upd_msg, col(color, RST));
            sleep_ms(1000);
            end_black_screen(color);
            begin_black_screen(color);
            return;
        }

        show_budget_bar_in_confirmation(lang, color, term_w, curr, bg, get_current_spent());

        char del_msg[96];
        snprintf(del_msg, sizeof(del_msg), "%s #%d.", msg(lang, MSG_DELETED_ENTRY), target);
        print_centered(term_w, (int)strlen(del_msg), col(color, GRN), del_msg, col(color, RST));
        sleep_ms(1000);
        end_black_screen(color);
    }
}

int main(void) {
    int color = use_color();
    int term_w = get_term_width();
    const char *bg = color ? BG_BLK : "";
    char currency[MAX_CURR];
    ActiveLanguage lang;
    UndoSnapshot undo = { 0, 0, 0.0, NULL, 0 };
    char choice_buf[32];

    enable_utf8_console();
    configure_language(&lang, "en");

    show_intro_screen(color, term_w);
    term_w = get_term_width();
    show_language_screen(color, term_w, &lang);
    term_w = get_term_width();
    show_currency_screen(&lang, color, term_w, currency, sizeof(currency));
    term_w = get_term_width();
    show_start_balance_screen(&lang, color, term_w, currency);

    while (1) {
        int has_expenses = (get_expense_count() > 0) ? 1 : 0;
        int has_report = summary_report_exists();
        int max_opt = has_expenses ? 6 : 5;
        int choice = 0;

        term_w = get_term_width();
        if (color) {
            printf("%s", CLR_SCR);
        }
        print_banner(&lang, color, term_w, currency);
        print_menu(&lang, color, term_w, has_expenses, has_report, undo.valid);

        if (!read_line_trimmed(choice_buf, sizeof(choice_buf))) {
            break;
        }

        if (choice_buf[0] != '\0' && choice_buf[1] == '\0' &&
            tolower((unsigned char)choice_buf[0]) == 'e') {
            begin_black_screen(color);
            export_summary_report(&lang, color, term_w, currency);
            end_black_screen(color);
            continue;
        }

        if (choice_buf[0] != '\0' && choice_buf[1] == '\0' &&
            tolower((unsigned char)choice_buf[0]) == 'd' && has_report) {
            delete_summary_report(&lang, color, term_w);
            continue;
        }

        if (choice_buf[0] != '\0' && choice_buf[1] == '\0' &&
            tolower((unsigned char)choice_buf[0]) == 'u' && undo.valid) {
            begin_black_screen(color);
            if (restore_undo_snapshot(&undo)) {
                const char *ok = "[UNDO] Last change restored.";
                print_centered(term_w, (int)strlen(ok), col(color, GRN), ok, col(color, RST));
            } else {
                const char *fail = "[ERROR] Could not restore snapshot.";
                print_centered(term_w, (int)strlen(fail), col(color, RED), fail, col(color, RST));
            }
            sleep_ms(1000);
            end_black_screen(color);
            continue;
        }

        if (!parse_strict_int(choice_buf, 1, max_opt, &choice)) {
            if (parse_strict_int(choice_buf, -1000000, 1000000, &choice)) {
                const char *warn = has_expenses ? msg(&lang, MSG_INVALID_6) : msg(&lang, MSG_INVALID_5);
                print_centered(term_w, (int)strlen(warn), col(color, YEL), warn, col(color, RST));
            } else {
                const char *err = msg(&lang, MSG_ENTER_NUMBER);
                print_centered(term_w, (int)strlen(err), col(color, RED), err, col(color, RST));
            }
            sleep_ms(950);
            continue;
        }

        if (choice == 1) {
            begin_black_screen(color);
            add_expense(&lang, color, term_w, currency, bg, &undo);
            end_black_screen(color);
        } else if (choice == 2) {
            view_expenses(&lang, color, term_w, currency, &undo);
            wait_for_return_to_menu(&lang, color, term_w, bg);
            end_black_screen(color);
        } else if (choice == 3) {
            delete_expense(&lang, color, term_w, currency, bg, &undo);
            wait_for_return_to_menu(&lang, color, term_w, bg);
            end_black_screen(color);
        } else if (has_expenses && choice == 4) {
            begin_black_screen(color);
            edit_expense(&lang, color, term_w, currency, bg, &undo);
            wait_for_return_to_menu(&lang, color, term_w, bg);
            end_black_screen(color);
        } else if ((!has_expenses && choice == 4) || (has_expenses && choice == 5)) {
            begin_black_screen(color);
            change_balance(&lang, color, term_w, currency, bg, &undo);
            wait_for_return_to_menu(&lang, color, term_w, bg);
            end_black_screen(color);
        } else if ((!has_expenses && choice == 5) || (has_expenses && choice == 6)) {
            term_w = get_term_width();
            show_exit_screen(&lang, color, term_w);
            break;
        }
    }

    clear_undo_snapshot(&undo);
    return 0;
}
