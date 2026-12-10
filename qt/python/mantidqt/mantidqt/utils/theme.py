from mantid.kernel import ConfigService
import mantid.kernel.environment as mtd_env
from qtpy.QtCore import Qt
from qtpy.QtGui import QColor, QPalette
from qtpy.QtWidgets import QApplication

COLOR_SCHEME_SETTING = "workbench.color_scheme"
# Before Workbench had a colour scheme setting, only the script editor could be made dark
LEGACY_EDITOR_DARK_THEME_SETTING = "editors.apply_dark_theme"

SYSTEM_SCHEME = "System"
LIGHT_SCHEME = "Light"
DARK_SCHEME = "Dark"
COLOR_SCHEMES = [SYSTEM_SCHEME, LIGHT_SCHEME, DARK_SCHEME]

# The application's own style, kept when Windows switches to Fusion for dark mode so that light mode can go back to it
_windows_light_style = None


def is_dark_mode() -> bool:
    app = QApplication.instance()
    return app is not None and app.styleHints().colorScheme() == Qt.ColorScheme.Dark


def color_scheme_choice(setting: str, legacy_editor_dark_theme: str = "") -> str:
    """
    Returns the colour scheme chosen in the settings: one of COLOR_SCHEMES.
    :param setting: The value of the colour scheme setting
    :param legacy_editor_dark_theme: The value of the old script editor dark theme setting. It is used only if no
                                     colour scheme has been chosen, so that a user who chose the dark editor gets Dark.
    """
    setting = setting.strip().lower()
    for scheme in COLOR_SCHEMES:
        if setting == scheme.lower():
            return scheme
    return DARK_SCHEME if legacy_editor_dark_theme.strip().lower() == "true" else SYSTEM_SCHEME


def saved_color_scheme() -> str:
    """Returns the colour scheme saved in the user's settings: one of COLOR_SCHEMES."""
    return color_scheme_choice(ConfigService.getString(COLOR_SCHEME_SETTING), ConfigService.getString(LEGACY_EDITOR_DARK_THEME_SETTING))


def apply_color_scheme(app: QApplication, scheme: str) -> None:
    """
    Makes the application light or dark, whatever the system colour scheme is. SYSTEM_SCHEME follows the system's.
    It can be called again to switch while the application runs, but colours that a widget chose when it was made
    stay until the widget is made again.
    :param app: The application
    :param scheme: One of COLOR_SCHEMES
    """
    if scheme == DARK_SCHEME:
        app.styleHints().setColorScheme(Qt.ColorScheme.Dark)
    elif scheme == LIGHT_SCHEME:
        app.styleHints().setColorScheme(Qt.ColorScheme.Light)
    else:
        app.styleHints().unsetColorScheme()
    # The new scheme is reported, and the theme's palette changed, only once Qt handles the change event
    app.processEvents()
    _set_palette(app)
    # A widget with a style sheet keeps the palette it had when the sheet was applied, so apply it again
    for widget in app.allWidgets():
        if widget.styleSheet():
            widget.setStyleSheet(widget.styleSheet())


def _set_palette(app: QApplication) -> None:
    """Sets the application palette for the current colour scheme."""
    global _windows_light_style
    # Drop any palette set before, so that the theme's palette for the current colour scheme is used
    app.setPalette(QPalette())
    if mtd_env.is_linux():
        # Don't try to use the system GTK palette instead apply the standard theme palette
        app.setPalette(app.style().standardPalette())
    elif mtd_env.is_windows():
        if app.styleHints().colorScheme() == Qt.ColorScheme.Dark:
            # Qt's own Windows style has no dark palette, so Fusion is used for dark mode
            if _windows_light_style is None:
                _windows_light_style = app.style().name()
            app.setStyle("Fusion")
            palette = app.palette()
            if hasattr(QPalette.ColorRole, "Accent"):
                palette.setColor(QPalette.ColorRole.Accent, QColor("#9a9a9a"))  # ticked fill
            app.setPalette(palette)
        elif _windows_light_style is not None and app.style().name().lower() == "fusion":
            # switched back to light mode while running
            app.setStyle(_windows_light_style)


DARK_FACECOLOR = "#1d1d1d"


def __getattr__(name: str):
    # THEME_FG is worked out each time it is imported, not once when this module is loaded:
    # Workbench loads this module before it applies the colour scheme chosen in the settings.
    if name == "THEME_FG":
        return "w" if is_dark_mode() else "k"
    raise AttributeError(f"module {__name__!r} has no attribute {name!r}")
