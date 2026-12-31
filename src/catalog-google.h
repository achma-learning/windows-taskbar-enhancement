/* catalog-google.h — what Google Hub offers. Same fields as catalog-ai.h;
   here every entry has a group, and each group is one submenu. Arranged for
   medical research, study and computing: those groups come first. Favourites
   follow the same order, with a line between groups. Never rename an id. */
#define APP_NAME      L"Google Hub"
#define RUN_NAME      L"AchmaGoogleHubTray"
#define WND_CLASS     L"AchmaGoogleHubTray.Main"
#define MUTEX_NAME    L"Local\\AchmaGoogleHubTray.Single"
#define INI_NAME      L"google-hub-tray.ini"
#define DEFAULT_ID    L"gemini"
#define HOTKEY_VK     'G'
#define HOTKEY_TEXT   L"Ctrl+Alt+G"
#define LIST_LABEL    L"My links"
#define WORD_ONE      L"app"
#define WORD_MANY     L"links"
#define CUSTOM_EX1    L"; Shared with me"
#define CUSTOM_URL1   L"https://drive.google.com/drive/shared-with-me"

#define G_MED   L"Medical research"
#define G_LEARN L"Study && learn"
#define G_PLAN  L"Organise"
#define G_WORK  L"Write && share"
#define G_DEV   L"Code && tech"
#define G_MAKE  L"Create with AI"
#define G_LIFE  L"Everyday"
#define G_PLAY  L"Watch && play"
#define G_ACC   L"Account && devices"
#define ANTIGRAVITY_EXE L"%LOCALAPPDATA%\\Programs\\antigravity\\Antigravity.exe"
#define BLUE   RGB(0x42,0x85,0xf4)
#define RED    RGB(0xea,0x43,0x35)
#define YELLOW RGB(0xf0,0xa0,0x00)
#define GREEN  RGB(0x34,0xa8,0x53)
#define PURPLE RGB(0x94,0x5c,0xe0)
#define GREY   RGB(0x5f,0x63,0x68)

static const Builtin BUILTIN[] = {
 {L"scholar",          L"Scholar",            L"medical && all papers", G_MED, L"https://scholar.google.com/", NULL, BLUE, TRUE},
 {L"pubmed",           L"PubMed",             L"NIH, not Google", G_MED, L"https://pubmed.ncbi.nlm.nih.gov/", NULL, BLUE, TRUE},
 {L"scholar-lib",      L"Scholar library",    L"saved papers", G_MED, L"https://scholar.google.com/scholar?scilib=1", NULL, BLUE, FALSE},
 {L"scholar-alerts",   L"Scholar alerts",     L"new papers by e-mail", G_MED, L"https://scholar.google.com/scholar_alerts?view_op=list_alerts", NULL, BLUE, FALSE},
 {L"datasets",         L"Dataset Search",     L"", G_MED, L"https://datasetsearch.research.google.com/", NULL, BLUE, FALSE},
 {L"alphafold",        L"AlphaFold Server",   L"protein structures", G_MED, L"https://alphafoldserver.com/", NULL, BLUE, FALSE},
 {L"labs-science",     L"Labs for science",   L"AI research tools", G_MED, L"https://labs.google/science", NULL, GREY, FALSE},
 {L"patents",          L"Patents",            L"", G_MED, L"https://patents.google.com/", NULL, BLUE, FALSE},
 {L"alerts",           L"Alerts",             L"web news by e-mail", G_MED, L"https://www.google.com/alerts", NULL, YELLOW, FALSE},
 {L"trends",           L"Trends",             L"", G_MED, L"https://trends.google.com/", NULL, BLUE, FALSE},

 {L"gemini",           L"Gemini",             L"", G_LEARN, L"https://gemini.google.com/", NULL, BLUE, TRUE},
 {L"notebook",         L"Gemini Notebook",    L"formerly NotebookLM", G_LEARN, L"https://notebook.google.com/", NULL, GREY, TRUE},
 {L"learnabout",       L"Learn About",        L"AI tutor", G_LEARN, L"https://learning.google.com/experiments/learn-about", NULL, GREEN, FALSE},
 {L"illuminate",       L"Illuminate",         L"papers as audio", G_LEARN, L"https://illuminate.google.com/", NULL, PURPLE, FALSE},
 {L"books",            L"Books",              L"", G_LEARN, L"https://books.google.com/", NULL, BLUE, FALSE},
 {L"translate",        L"Translate",          L"", G_LEARN, L"https://translate.google.com/", NULL, BLUE, FALSE},
 {L"classroom",        L"Classroom",          L"", G_LEARN, L"https://classroom.google.com/", NULL, GREEN, FALSE},
 {L"skills",           L"Google Skills",      L"cloud && AI courses", G_LEARN, L"https://www.skills.google/", NULL, BLUE, FALSE},

 {L"calendar",         L"Calendar",           L"", G_PLAN, L"https://calendar.google.com/", NULL, BLUE, TRUE},
 {L"tasks",            L"Tasks",              L"", G_PLAN, L"https://tasks.google.com/", NULL, BLUE, TRUE},
 {L"keep",             L"Keep",               L"", G_PLAN, L"https://keep.google.com/", NULL, YELLOW, TRUE},
 {L"drive",            L"Drive",              L"", G_PLAN, L"https://drive.google.com/", NULL, GREEN, TRUE},
 {L"gmail",            L"Gmail",              L"", G_PLAN, L"https://mail.google.com/", NULL, RED, TRUE},
 {L"contacts",         L"Contacts",           L"", G_PLAN, L"https://contacts.google.com/", NULL, BLUE, FALSE},

 {L"docs",             L"Docs",               L"", G_WORK, L"https://docs.google.com/document/", NULL, BLUE, FALSE},
 {L"sheets",           L"Sheets",             L"", G_WORK, L"https://sheets.google.com/", NULL, GREEN, FALSE},
 {L"slides",           L"Slides",             L"", G_WORK, L"https://slides.google.com/", NULL, YELLOW, FALSE},
 {L"forms",            L"Forms",              L"", G_WORK, L"https://forms.google.com/", NULL, PURPLE, FALSE},
 {L"drawings",         L"Drawings",           L"new drawing", G_WORK, L"https://docs.google.com/drawings/create", NULL, RED, FALSE},
 {L"sites",            L"Sites",              L"", G_WORK, L"https://sites.google.com/", NULL, PURPLE, FALSE},
 {L"vids",             L"Vids",               L"", G_WORK, L"https://docs.google.com/videos", NULL, PURPLE, FALSE},
 {L"meet",             L"Meet",               L"", G_WORK, L"https://meet.google.com/", NULL, GREEN, FALSE},
 {L"chat",             L"Chat",               L"", G_WORK, L"https://chat.google.com/", NULL, GREEN, FALSE},
 {L"groups",           L"Groups",             L"", G_WORK, L"https://groups.google.com/", NULL, BLUE, FALSE},

 {L"aistudio",         L"AI Studio",          L"", G_DEV, L"https://aistudio.google.com/", NULL, BLUE, TRUE},
 {L"colab",            L"Colab",              L"", G_DEV, L"https://colab.research.google.com/", NULL, YELLOW, TRUE},
 {L"antigravity",      L"Antigravity",        L"web", G_DEV, L"https://antigravity.google.com/", NULL, GREEN, TRUE},
 {L"antigravity-app",  L"Antigravity (desktop app)", L"", G_DEV, L"https://antigravity.google/", ANTIGRAVITY_EXE, GREEN, FALSE},
 {L"antigravity-doc",  L"Antigravity docs",   L"", G_DEV, L"https://antigravity.google/docs/getting-started/", NULL, GREY, FALSE},
 {L"jules",            L"Jules",              L"", G_DEV, L"https://jules.google.com/", NULL, PURPLE, FALSE},
 {L"stitch",           L"Stitch",             L"", G_DEV, L"https://stitch.google.com/", NULL, PURPLE, FALSE},
 {L"gemini-api",       L"Gemini API docs",    L"", G_DEV, L"https://ai.google.dev/gemini-api/docs", NULL, GREY, FALSE},
 {L"codewiki",         L"Code Wiki",          L"explains a repository", G_DEV, L"https://codewiki.google/", NULL, BLUE, FALSE},
 {L"codelabs",         L"Codelabs",           L"guided coding", G_DEV, L"https://codelabs.developers.google.com/", NULL, GREEN, FALSE},
 {L"appsscript",       L"Apps Script",        L"automate Docs && Sheets", G_DEV, L"https://script.google.com/home", NULL, BLUE, FALSE},
 {L"cloud",            L"Cloud Console",      L"", G_DEV, L"https://console.cloud.google.com/", NULL, BLUE, FALSE},
 {L"cloudshell",       L"Cloud Shell",        L"Linux in the browser", G_DEV, L"https://shell.cloud.google.com/", NULL, BLUE, FALSE},
 {L"firebase",         L"Firebase",           L"", G_DEV, L"https://console.firebase.google.com/", NULL, YELLOW, FALSE},
 {L"fonts",            L"Fonts",              L"", G_DEV, L"https://fonts.google.com/", NULL, BLUE, FALSE},
 {L"devprogram",       L"Developer Program",  L"", G_DEV, L"https://developers.google.com/program", NULL, RED, FALSE},

 {L"flow",             L"Flow",               L"video && images", G_MAKE, L"https://flow.google.com/", NULL, RED, FALSE},
 {L"flowmusic",        L"Flow Music",         L"", G_MAKE, L"https://www.flowmusic.app/", NULL, PURPLE, FALSE},
 {L"pics",             L"Pics",               L"", G_MAKE, L"https://pics.google.com/", NULL, YELLOW, FALSE},
 {L"pomelli",          L"Pomelli",            L"", G_MAKE, L"https://labs.google.com/pomelli/about/", NULL, GREEN, FALSE},
 {L"labs",             L"Google Labs",        L"all experiments", G_MAKE, L"https://labs.google/", NULL, GREY, FALSE},

 {L"search",           L"Google Search",      L"", G_LIFE, L"https://www.google.com/", NULL, BLUE, FALSE},
 {L"aimode",           L"Search AI Mode",     L"", G_LIFE, L"https://www.google.com/ai", NULL, BLUE, FALSE},
 {L"photos",           L"Photos",             L"", G_LIFE, L"https://photos.google.com/", NULL, RED, FALSE},
 {L"maps",             L"Maps",               L"", G_LIFE, L"https://maps.google.com/", NULL, GREEN, FALSE},
 {L"earth",            L"Earth",              L"", G_LIFE, L"https://earth.google.com/web/", NULL, BLUE, FALSE},
 {L"news",             L"News",               L"", G_LIFE, L"https://news.google.com/", NULL, BLUE, FALSE},
 {L"messages",         L"Messages",           L"SMS from your phone", G_LIFE, L"https://messages.google.com/web/", NULL, BLUE, FALSE},
 {L"lens",             L"Lens",               L"about", G_LIFE, L"https://lens.google/", NULL, BLUE, FALSE},
 {L"shopping",         L"Shopping",           L"", G_LIFE, L"https://shopping.google.com/", NULL, BLUE, FALSE},
 {L"finance",          L"Finance",            L"", G_LIFE, L"https://www.google.com/finance/", NULL, GREEN, FALSE},
 {L"travel",           L"Travel",             L"", G_LIFE, L"https://www.google.com/travel/", NULL, BLUE, FALSE},
 {L"flights",          L"Flights",            L"", G_LIFE, L"https://www.google.com/travel/flights", NULL, BLUE, FALSE},
 {L"waze",             L"Waze",               L"live map", G_LIFE, L"https://www.waze.com/live-map/", NULL, GREY, FALSE},
 {L"arts",             L"Arts && Culture",    L"", G_LIFE, L"https://artsandculture.google.com/", NULL, RED, FALSE},
 {L"home",             L"Google Home",        L"", G_LIFE, L"https://home.google.com/", NULL, YELLOW, FALSE},

 {L"youtube",          L"YouTube",            L"", G_PLAY, L"https://www.youtube.com/", NULL, RED, FALSE},
 {L"ytmusic",          L"YouTube Music",      L"", G_PLAY, L"https://music.youtube.com/", NULL, RED, FALSE},
 {L"ytkids",           L"YouTube Kids",       L"", G_PLAY, L"https://www.youtubekids.com/", NULL, RED, FALSE},
 {L"tv",               L"Google TV",          L"", G_PLAY, L"https://tv.google/", NULL, BLUE, FALSE},
 {L"play",             L"Google Play",        L"", G_PLAY, L"https://play.google.com/store/", NULL, GREEN, FALSE},
 {L"games",            L"Play Games",         L"", G_PLAY, L"https://play.google.com/googleplaygames", NULL, GREEN, FALSE},

 {L"account",          L"Google Account",     L"", G_ACC, L"https://myaccount.google.com/", NULL, GREY, FALSE},
 {L"one",              L"Google One",         L"plan && storage", G_ACC, L"https://one.google.com/", NULL, BLUE, FALSE},
 {L"passwords",        L"Password Manager",   L"", G_ACC, L"https://passwords.google.com/", NULL, GREY, FALSE},
 {L"wallet",           L"Wallet",             L"", G_ACC, L"https://wallet.google.com/", NULL, GREEN, FALSE},
 {L"pay",              L"Google Pay",         L"", G_ACC, L"https://pay.google.com/", NULL, BLUE, FALSE},
 {L"findhub",          L"Find Hub",           L"find a lost phone", G_ACC, L"https://www.google.com/android/find/", NULL, GREEN, FALSE},
 {L"family",           L"Family Link",        L"", G_ACC, L"https://familylink.google.com/", NULL, BLUE, FALSE},
 {L"store",            L"Google Store",       L"", G_ACC, L"https://store.google.com/", NULL, GREY, FALSE},
};
