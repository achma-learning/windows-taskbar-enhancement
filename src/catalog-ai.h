/* catalog-ai.h — what AI Hub offers. Keep in step with SERVICES in pages/ai-hub.html.
   Fields: id (stable, stored in settings), name, provider, group (NULL = main list),
   url, app (a desktop program tried first, may be NULL), colour, favourite by default. */
#define APP_NAME      L"AI Hub"
#define RUN_NAME      L"AchmaAIHubTray"
#define WND_CLASS     L"AchmaAIHubTray.Main"
#define MUTEX_NAME    L"Local\\AchmaAIHubTray.Single"
#define INI_NAME      L"ai-hub-tray.ini"
#define DEFAULT_ID    L"claude"
#define HOTKEY_VK     'A'
#define HOTKEY_TEXT   L"Ctrl+Alt+A"
#define HUB_PAGE      L"ai-hub.html"
#define LIST_LABEL    L"Assistants"
#define WORD_ONE      L"assistant"
#define WORD_MANY     L"assistants"
#define CUSTOM_EX1    L"; Claude Projects"
#define CUSTOM_URL1   L"https://claude.ai/projects"

#define GAI L"Google AI"
#define ANTIGRAVITY_EXE L"%LOCALAPPDATA%\\Programs\\antigravity\\Antigravity.exe"

static const Builtin BUILTIN[] = {
 {L"chatgpt",    L"ChatGPT",     L"OpenAI",       NULL, L"https://chatgpt.com/",            NULL, RGB(0x10,0xa3,0x7f), TRUE },
 {L"claude",     L"Claude",      L"Anthropic",    NULL, L"https://claude.ai/new",           NULL, RGB(0xd9,0x77,0x57), TRUE },
 {L"gemini",     L"Gemini",      L"Google",       GAI,  L"https://gemini.google.com/",      NULL, RGB(0x42,0x85,0xf4), TRUE },
 {L"antigravity",L"Antigravity", L"Google",       GAI,  L"https://antigravity.google.com/", NULL, RGB(0x34,0xa8,0x53), TRUE },
 {L"deepseek",   L"DeepSeek",    L"DeepSeek",     NULL, L"https://chat.deepseek.com/",      NULL, RGB(0x4d,0x78,0xff), TRUE },
 {L"perplexity", L"Perplexity",  L"Perplexity",   NULL, L"https://www.perplexity.ai/",      NULL, RGB(0x20,0xb8,0xcd), TRUE },
 {L"antigravity-app", L"Antigravity (desktop app)", L"Google", GAI, L"https://antigravity.google/", ANTIGRAVITY_EXE, RGB(0x34,0xa8,0x53), FALSE},
 {L"notebooklm", L"Gemini Notebook", L"Google",   GAI,  L"https://notebook.google.com/",    NULL, RGB(0x5f,0x63,0x68), FALSE},
 {L"aistudio",   L"AI Studio",   L"Google",       GAI,  L"https://aistudio.google.com/",    NULL, RGB(0x1a,0x73,0xe8), FALSE},
 {L"flow",       L"Flow",        L"Google",       GAI,  L"https://flow.google.com/",        NULL, RGB(0xea,0x43,0x35), FALSE},
 {L"flowmusic",  L"Flow Music",  L"Google",       GAI,  L"https://www.flowmusic.app/",      NULL, RGB(0xc0,0x4a,0xd6), FALSE},
 {L"stitch",     L"Stitch",      L"Google",       GAI,  L"https://stitch.google.com/",      NULL, RGB(0x7c,0x5c,0xff), FALSE},
 {L"jules",      L"Jules",       L"Google",       GAI,  L"https://jules.google.com/",       NULL, RGB(0x71,0x5c,0xd7), FALSE},
 {L"colab",      L"Colab",       L"Google",       GAI,  L"https://colab.research.google.com/", NULL, RGB(0xf9,0xab,0x00), FALSE},
 {L"googlepics", L"Google Pics", L"Google",       GAI,  L"https://pics.google.com/",        NULL, RGB(0xe8,0x71,0x0a), FALSE},
 {L"googlevids", L"Google Vids", L"Google",       GAI,  L"https://docs.google.com/videos",  NULL, RGB(0x94,0x5c,0xe0), FALSE},
 {L"pomelli",    L"Pomelli",     L"Google",       GAI,  L"https://labs.google.com/pomelli/about/", NULL, RGB(0x2e,0x9c,0x8f), FALSE},
 {L"aimode",     L"Search AI Mode", L"Google",    GAI,  L"https://www.google.com/ai",       NULL, RGB(0x42,0x85,0xf4), FALSE},
 {L"grok",       L"Grok",        L"xAI",          NULL, L"https://grok.com/",               NULL, RGB(0x8a,0x8f,0x9c), FALSE},
 {L"kimi",       L"Kimi",        L"Moonshot AI",  NULL, L"https://www.kimi.com/",           NULL, RGB(0x69,0x5c,0xff), FALSE},
 {L"mistral",    L"Le Chat",     L"Mistral AI",   NULL, L"https://chat.mistral.ai/",        NULL, RGB(0xff,0x70,0x00), FALSE},
 {L"qwen",       L"Qwen",        L"Alibaba",      NULL, L"https://chat.qwen.ai/",           NULL, RGB(0x62,0x57,0xee), FALSE},
 {L"copilot",    L"Copilot",     L"Microsoft",    NULL, L"https://copilot.microsoft.com/",  NULL, RGB(0x36,0xa5,0xff), FALSE},
 {L"metaai",     L"Meta AI",     L"Meta",         NULL, L"https://www.meta.ai/",            NULL, RGB(0x08,0x7c,0xff), FALSE},
 {L"huggingchat",L"HuggingChat", L"Hugging Face", NULL, L"https://huggingface.co/chat/",    NULL, RGB(0xff,0x9d,0x00), FALSE},
 {L"poe",        L"Poe",         L"Quora",        NULL, L"https://poe.com/",                NULL, RGB(0x8b,0x5c,0xf6), FALSE},
};
