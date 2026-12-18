# Génère Content/Splash/Splash.bmp : image affichée par Windows pendant le démarrage du moteur, avant que la
# fenêtre du jeu existe (sinon l'écran reste vide plusieurs secondes). Le fichier est copié dans le build packagé
# automatiquement (WinPlatform.Automation.cs). Couleurs reprises du thème du menu (UMenuTheme), converties en sRGB.
# Usage : python SourceArt/_Scripts/make_splash.py

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

# SPLASH_TAILLE [px] : petite fenêtre centrée, comme les splash Unreal habituels.
WIDTH, HEIGHT = 640, 320
BACKGROUND = (8, 22, 36)      # bleu nuit, proche de FadeColor / PanelColor du menu
TITLE_COLOR = (235, 247, 255)  # TextColor
MUTED_COLOR = (150, 196, 214)  # TextMutedColor
ACCENT = (64, 232, 214)        # FocusOutlineColor

TITLE = "FIH2"
SUBTITLE = "Faites vivre votre récif"
STATUS = "Démarrage…"

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "Content" / "Splash" / "Splash.bmp"
FONTS = Path("C:/Windows/Fonts")


def font(name: str, size: int) -> ImageFont.FreeTypeFont:
    return ImageFont.truetype(str(FONTS / name), size)


def centered(draw: ImageDraw.ImageDraw, y: int, text: str, fnt, fill) -> None:
    left, _, right, _ = draw.textbbox((0, 0), text, font=fnt)
    draw.text(((WIDTH - (right - left)) / 2 - left, y), text, font=fnt, fill=fill)


def main() -> None:
    img = Image.new("RGB", (WIDTH, HEIGHT), BACKGROUND)
    draw = ImageDraw.Draw(img)
    centered(draw, 70, TITLE, font("segoeuib.ttf", 96), TITLE_COLOR)
    centered(draw, 200, SUBTITLE, font("segoeui.ttf", 24), MUTED_COLOR)
    # Fine ligne d'accent et état en bas.
    draw.rectangle((WIDTH / 2 - 60, 244, WIDTH / 2 + 60, 246), fill=ACCENT)
    centered(draw, 270, STATUS, font("segoeui.ttf", 18), MUTED_COLOR)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    img.save(OUT, format="BMP")
    print(f"Écrit : {OUT}")


if __name__ == "__main__":
    main()
