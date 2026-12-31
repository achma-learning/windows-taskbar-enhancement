#!/usr/bin/env python3
"""make-google-icons.py — download the product icons Google publishes and pack them
into icons/google-apps.png (one row of 64 px cells per 10) and google-icons.h.

Only needed when an icon is added or Google changes one; the result is committed.
Sources: about.google/products and the apps' own pages. Needs Pillow.
"""
import io, os, urllib.request
from PIL import Image, ImageChops, ImageDraw

SOURCES = {
    "aistudio": "https://www.gstatic.com/images/branding/productlogos/ai_studio/v1/web-96dp/logo_ai_studio_color_2x_web_96dp.png",
    "alerts": "https://www.gstatic.com/images/branding/productlogos/alerts/v7/web-96dp/logo_alerts_color_2x_web_96dp.png",
    "antigravity": "https://antigravity.google/assets/image/antigravity-logo.png",
    "arts": "https://www.gstatic.com/marketing-cms/assets/images/cd/bf/3b2c73db48c0831c33a4c0f51ef4/arts-culture.png=s96",
    "books": "https://www.gstatic.com/marketing-cms/assets/images/f1/2a/9808c40543f58a1d7eb81ccbae6a/playbooks.png=s96",
    "calendar": "https://www.gstatic.com/marketing-cms/assets/images/66/89/f778a1de49ea98641f402886ce6a/logo-calendar-2026-color-2x-web-64dp.webp=s96",
    "chat": "https://www.gstatic.com/marketing-cms/assets/images/0a/bb/b58b03614562a211520a0cf81ca7/logo-chat-2026-color-2x-web-64dp.webp=s96",
    "classroom": "https://www.gstatic.com/marketing-cms/assets/images/a8/90/117a98e54990abc49964768973f7/classroom.png=s96",
    "colab": "https://ssl.gstatic.com/colaboratory-static/common/67435152e9df7e728fd4c78fd731e654/img/favicon.ico",
    "contacts": "https://www.gstatic.com/marketing-cms/assets/images/e3/5d/9c0db1234c21a9b48afcca530baf/contacts-1.webp=s96",
    "devprogram": "https://www.gstatic.com/devrel-devsite/prod/v44f2b410b630921124fa07b0778c464f7712d8f06e1bd27c873fa41e09eb5079/developers/images/touchicon-180-new.png",
    "docs": "https://www.gstatic.com/marketing-cms/assets/images/3f/a8/73db6d7b4aedafe318b3a94d2dc9/logo-docs-2026-color-2x-web-64dp.webp=s96",
    "drawings": "https://www.gstatic.com/images/branding/productlogos/drawings/v7/web-96dp/logo_drawings_color_2x_web_96dp.png",
    "drive": "https://www.gstatic.com/marketing-cms/assets/images/53/ed/91a2405a4aa28e40fc8c4d5d934d/logo-drive-2026-color-2x-web-64dp.webp=s96",
    "earth": "https://www.gstatic.com/marketing-cms/assets/images/73/02/5a9bacb742c69d17bb3fb4797890/earth.png=s96",
    "family": "https://www.gstatic.com/marketing-cms/assets/images/b6/2e/c77ecdd849339f41fb2f3069a724/familylink.png=s96",
    "finance": "https://www.gstatic.com/marketing-cms/assets/images/a5/d1/188840bd4a5fa710f5d2545ec8e6/finance.png=s96",
    "findhub": "https://www.gstatic.com/marketing-cms/assets/images/63/72/1295503f4878b51086a683a6a4f6/findmydevice.png=s96",
    "flights": "https://www.gstatic.com/marketing-cms/assets/images/7b/24/64ccdd9d4b12b3b6f81690f66959/flights.png=s96",
    "flow": "https://www.gstatic.com/aitestkitchen/website/flow/favicon/flow_icon_192.png",
    "flowmusic": "https://www.flowmusic.app/icon-192.png",
    "fonts": "https://www.gstatic.com/marketing-cms/assets/images/89/27/86b898004d8498d99297ac781423/fonts.png=s96",
    "forms": "https://www.gstatic.com/marketing-cms/assets/images/e5/53/4eeb8e6545928b5d734fe94735af/logo-forms-2026-color-2x-web-64dp.webp=s96",
    "games": "https://www.gstatic.com/marketing-cms/assets/images/b9/6a/34ef0b274cf08afdbcd8845791b3/playgames.png=s96",
    "gemini": "https://www.gstatic.com/marketing-cms/assets/images/a4/97/92c1ec494d129f3fb8d7caa91584/gemini-update.png=s96",
    "gmail": "https://www.gstatic.com/marketing-cms/assets/images/3b/69/c8499c0b4d33a35b4cd4ca975e79/logo-gmail-2026-color-2x-web-64dp.webp=s96",
    "groups": "https://www.gstatic.com/images/branding/productlogos/groups/v9/web-96dp/logo_groups_color_2x_web_96dp.png",
    "home": "https://www.gstatic.com/marketing-cms/assets/images/67/0c/d26c7da64ce1abad9e65850e007c/logo-home-app-color-2x-web-64dp.webp=s96",
    "jules": "https://www.gstatic.com/labs-code/code-app/favicon-48x48.png",
    "keep": "https://www.gstatic.com/marketing-cms/assets/images/5a/76/ebdf2c2e4b99921cc019c2a1b0b8/logo-keep-2026-color-2x-web-64dp.webp=s96",
    "labs": "https://www.gstatic.com/marketing-cms/assets/images/36/5d/b912e4fc430384acd542dd551ed9/labs.png=s96",
    "lens": "https://www.gstatic.com/marketing-cms/assets/images/d4/7b/25b18cd842a49cdcfb8c355daa1a/lens.png=s96",
    "maps": "https://www.gstatic.com/marketing-cms/assets/images/55/0e/c70d6751460a973c06968f0b64e0/logo-maps-2025-color-2x-web-96dp.webp=s96",
    "meet": "https://www.gstatic.com/marketing-cms/assets/images/16/14/b7dcd9b94b55a02ae3034932200c/logo-meet-2026-color-2x-web-64dp.webp=s96",
    "messages": "https://www.gstatic.com/marketing-cms/assets/images/06/b9/44f3cf3f41a384e255a0037a6a45/messages.webp=s96",
    "news": "https://www.gstatic.com/marketing-cms/assets/images/ec/ca/17131dff4c4fa87ba0491b991ae3/news.png=s96",
    "notebook": "https://www.gstatic.com/marketing-cms/assets/images/a3/46/5f055f684939bd031e9a36d611df/image-59.webp=s96",
    "one": "https://www.gstatic.com/marketing-cms/assets/images/c5/85/163c5a584b3fb79490149a2ed3cf/one.png=s96",
    "passwords": "https://www.gstatic.com/images/branding/productlogos/password_manager/v1/web-96dp/logo_password_manager_color_2x_web_96dp.png",
    "photos": "https://www.gstatic.com/marketing-cms/assets/images/a7/0a/1e0b030945d4a7464516e82fa508/logo-photos-2025-color-2x-web-64dp.webp=s96",
    "pics": "https://www.gstatic.com/images/branding/productlogos/google_pics/v1/web-96dp/logo_google_pics_color_2x_web_96dp.png",
    "play": "https://www.gstatic.com/marketing-cms/assets/images/28/fe/f27a2e8f401b92129b9b27764746/play.png=s96",
    "pomelli": "https://www.gstatic.com/_/bettany/MjAyNjEyMjEuMDBfcDA/foundry_about%2Fassets/favicon-48x48.png",
    "scholar": "https://www.gstatic.com/marketing-cms/assets/images/85/8d/cbb8047c41939c3212fbe237af6e/scholar.png=s96",
    "search": "https://www.gstatic.com/marketing-cms/assets/images/a8/cd/13111d7c4969a9969e67ec9ba24e/logo-googleg-gradient-color-2x-web-96dp.webp=s96",
    "sheets": "https://www.gstatic.com/marketing-cms/assets/images/14/7b/ad10ae6549cba0bbaf0c3545c1c0/logo-sheets-2026-color-2x-web-64dp.webp=s96",
    "shopping": "https://www.gstatic.com/marketing-cms/assets/images/bd/4e/d08cdce543ebb1a27770f6131948/shopping.png=s96",
    "sites": "https://www.gstatic.com/marketing-cms/assets/images/42/15/770f97904f198e8849104d182e4f/logo-sites-2026-color-2x-web-64dp.webp=s96",
    "slides": "https://www.gstatic.com/marketing-cms/assets/images/db/fe/044692414d4f998eeea576273b55/logo-slides-2026-color-2x-web-64dp.webp=s96",
    "stitch": "https://www.gstatic.com/labs-code/stitch/favicon-192x192.png",
    "tasks": "https://www.gstatic.com/marketing-cms/assets/images/12/ec/17c08d8843a58337e32d8aa16e18/logo-tasks-2026-color-2x-web-64dp.webp=s96",
    "translate": "https://www.gstatic.com/marketing-cms/assets/images/98/9d/0deda77e493ba72a8a1d0c7b7ead/translate.png=s96",
    "travel": "https://www.gstatic.com/marketing-cms/assets/images/02/02/eb55d72c46b5bf2db860614b2887/travel.png=s96",
    "trends": "https://www.gstatic.com/marketing-cms/assets/images/f7/0e/87753e914c56be7a2e5b5c0aea27/trends.png=s96",
    "tv": "https://www.gstatic.com/marketing-cms/assets/images/c1/09/85d6ebbe46c7b86133b742b37cce/tv.png=s96",
    "vids": "https://www.gstatic.com/images/branding/productlogos/vids/v2/web-96dp/logo_vids_color_2x_web_96dp.png",
    "wallet": "https://www.gstatic.com/marketing-cms/assets/images/c3/63/2de981d947f7a7999de09c0bea06/logo-wallet-color-2x-web-64dp.webp=s96",
    "waze": "https://www.gstatic.com/marketing-cms/assets/images/3f/a0/6c693124446298e082c9f24ceec5/waze.png=s96",
    "youtube": "https://www.gstatic.com/marketing-cms/assets/images/58/3f/ac28ee8b450e9e21be9d1626708a/youtube.png=s96",
    "ytkids": "https://www.gstatic.com/marketing-cms/assets/images/d9/70/dedb49224671be7a5808da380c90/youtubekids.png=s96",
    "ytmusic": "https://www.gstatic.com/marketing-cms/assets/images/0f/da/a0bda4234aa4920d5d436fd55ad6/youtubemusic.png=s96",
    "alphafold": "https://www.gstatic.com/images/branding/productlogos/google_deepmind/v3/web-96dp/logo_google_deepmind_color_2x_web_96dp.png",
    "pubmed": "https://cdn.ncbi.nlm.nih.gov/coreutils/nwds/img/favicons/favicon-192.png",
    "patents": "https://www.gstatic.com/images/branding/productlogos/patents/v7/web-96dp/logo_patents_color_2x_web_96dp.png",
    "illuminate": "https://www.gstatic.com/roma/assets/favicon.png",
    "learnabout": "https://www.gstatic.com/education/tmx/images/icons/learn-about-x.png",
    "codelabs": "https://www.gstatic.com/devrel-devsite/prod/v44f2b410b630921124fa07b0778c464f7712d8f06e1bd27c873fa41e09eb5079/codelabs/images/touchicon-180.png",
    "codewiki": "https://assets.codewiki.google/favicon.ico",
    "appsscript": "https://www.gstatic.com/images/branding/productlogos/apps_script/v10/web-96dp/logo_apps_script_color_2x_web_96dp.png",
    "cloud": "https://www.gstatic.com/images/branding/productlogos/google_cloud/v8/web-96dp/logo_google_cloud_color_2x_web_96dp.png",
    "firebase": "https://www.gstatic.com/images/branding/productlogos/firebase/v9/web-96dp/logo_firebase_color_2x_web_96dp.png",
}
# catalogue ids that share a picture
SAME = {"search": ["account", "aimode", "store", "pay", "datasets", "skills"], "antigravity": ["antigravity-app", "antigravity-doc"],
        "scholar": ["scholar-lib", "scholar-alerts"], "labs": ["labs-science"], "cloud": ["cloudshell"],
        "aistudio": ["gemini-api"], "notebook": ["notebooklm"], "pics": ["googlepics"], "vids": ["googlevids"]}
CELL, COLS = 64, 10
HERE = os.path.dirname(os.path.abspath(__file__))


def cell(url):
    req = urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"})
    im = Image.open(io.BytesIO(urllib.request.urlopen(req, timeout=30).read())).convert("RGBA")
    im = im.crop(im.getchannel("A").getbbox())
    k = 60 / max(im.size)
    im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.LANCZOS)
    if im.getpixel((0, 0))[3] == 255 and im.width == im.height:     # a full square: round it
        m = Image.new("L", (240, 240), 0)
        ImageDraw.Draw(m).rounded_rectangle([0, 0, 239, 239], radius=52, fill=255)
        im.putalpha(ImageChops.multiply(im.getchannel("A"), m.resize(im.size, Image.LANCZOS)))
    out = Image.new("RGBA", (CELL, CELL), (0, 0, 0, 0))
    out.paste(im, ((CELL - im.width) // 2, (CELL - im.height) // 2))
    return out


if __name__ == "__main__":
    ids = list(SOURCES)
    sheet = Image.new("RGBA", (COLS * CELL, -(-len(ids) // COLS) * CELL), (0, 0, 0, 0))
    rows = []
    for i, name in enumerate(ids):
        sheet.paste(cell(SOURCES[name]), (i % COLS * CELL, i // COLS * CELL))
        rows += [(n, i) for n in [name] + SAME.get(name, [])]
    sheet.save(os.path.join(HERE, "icons", "google-apps.png"), optimize=True)
    with open(os.path.join(HERE, "google-icons.h"), "w", newline="\n") as f:
        f.write("/* made by make-google-icons.py: catalogue id, cell in icons/google-apps.png */\n")
        f.write(f"#define GICON_CELL {CELL}\n#define GICON_COLS {COLS}\n")
        f.write("static const struct { const wchar_t *id; int cell; } GICONS[] = {\n")
        f.writelines(f' {{L"{n}", {i}}},\n' for n, i in rows)
        f.write("};\n")
    print(len(ids), "icons")
