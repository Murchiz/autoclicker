#include "translationmanager.h"

#include <QSettings>
#include <QVariantMap>
#include <unordered_map>

namespace {
using TranslationMap = std::unordered_map<QString, QString>;

const TranslationMap& englishTranslations()
{
    static const TranslationMap translations = {
        {QStringLiteral("app_title"), QStringLiteral("AutoClicker")},
        {QStringLiteral("update_ready"), QStringLiteral("Update ready. It will install when you close AutoClicker.")},
        {QStringLiteral("profiles_count"), QStringLiteral("Profiles: %1")},
        {QStringLiteral("language"), QStringLiteral("Language")},
        {QStringLiteral("press_target"), QStringLiteral("Press any key or mouse button to set target...")},
        {QStringLiteral("press_keybind"), QStringLiteral("Press any key or mouse button to set keybind...")},
        {QStringLiteral("empty_profiles"), QStringLiteral("No profiles added.\nClick 'Add Profile' to create one.")},
        {QStringLiteral("add_profile"), QStringLiteral("Add Profile")},
        {QStringLiteral("footer_hint"), QStringLiteral("Toggle: Press keybind once to start/stop | Hold: Keep keybind pressed")},
        {QStringLiteral("waiting_input"), QStringLiteral("Waiting for input...")},
        {QStringLiteral("cancel"), QStringLiteral("Cancel")},
        {QStringLiteral("target_button"), QStringLiteral("Target Button:")},
        {QStringLiteral("keybind"), QStringLiteral("Keybind:")},
        {QStringLiteral("set_target"), QStringLiteral("Select button")},
        {QStringLiteral("set_keybind"), QStringLiteral("Assign hotkey")},
        {QStringLiteral("frequency_sec"), QStringLiteral("Interval (sec):")},
        {QStringLiteral("conflict"), QStringLiteral("Already assigned to profile %1. Your previous keybind was kept.")},
        {QStringLiteral("pick_failed"), QStringLiteral("Could not select that point. Pick inside another window.")},
        {QStringLiteral("hooks_failed"), QStringLiteral("Input hooks unavailable. Recording and hotkeys may not work.")},
        {QStringLiteral("stop_all"), QStringLiteral("Stop all")},
        {QStringLiteral("duplicate"), QStringLiteral("Duplicate")},
        {QStringLiteral("cps"), QStringLiteral("Up to %1 clicks/sec")},
        {QStringLiteral("min_frequency_sec"), QStringLiteral("Min interval (sec):")},
        {QStringLiteral("max_frequency_sec"), QStringLiteral("Max interval (sec):")},
        {QStringLiteral("random_frequency"), QStringLiteral("Random")},
        {QStringLiteral("mode"), QStringLiteral("Mode:")},
        {QStringLiteral("click_method"), QStringLiteral("Send input to:")},
        {QStringLiteral("any_window"), QStringLiteral("Any window")},
        {QStringLiteral("pick_window"), QStringLiteral("Pick window")},
        {QStringLiteral("no_window_selected"), QStringLiteral("No window selected")},
        {QStringLiteral("window_unavailable"), QStringLiteral("No unique match for the saved window or control. Open it and start again, or pick another window.")},
        {QStringLiteral("window_pick_instructions"), QStringLiteral("Hover over the spot or control you want inside another app window and press F8. Press Esc to cancel.")},
        {QStringLiteral("send_input_details"), QStringLiteral("Sends Windows input to the selected foreground window. Mouse clicks use the live cursor position.\nPros: Works with more apps. Pauses and resumes automatically.\nCons: The window must be active and under the cursor. Some apps block simulated input.")},
        {QStringLiteral("post_message_details"), QStringLiteral("Posts mouse or keyboard messages to the selected control. Mouse clicks use the spot picked with F8.\nPros: Works in the background without moving the cursor or taking focus.\nCons: Some apps ignore posted messages, especially those that use raw input.")},
        {QStringLiteral("waiting_for_window"), QStringLiteral("PAUSED")},
        {QStringLiteral("input_failed"), QStringLiteral("Input could not be sent. Check the target window and permissions, or pick the window again.")},
        {QStringLiteral("toggle"), QStringLiteral("Toggle")},
        {QStringLiteral("hold"), QStringLiteral("Hold")},
        {QStringLiteral("active"), QStringLiteral("ACTIVE")},
        {QStringLiteral("inactive"), QStringLiteral("INACTIVE")},
        {QStringLiteral("use_key"), QStringLiteral("Use Key")},
        {QStringLiteral("stop"), QStringLiteral("Stop")},
        {QStringLiteral("start"), QStringLiteral("Start")}
    };
    return translations;
}

const TranslationMap& russianTranslations()
{
    static const TranslationMap translations = {
        {QStringLiteral("conflict"), QStringLiteral("Клавиша уже назначена профилю %1. Прежняя привязка сохранена.")},
        {QStringLiteral("pick_failed"), QStringLiteral("Не удалось выбрать точку. Выберите область внутри другого окна.")},
        {QStringLiteral("hooks_failed"), QStringLiteral("Не удалось подключить перехват ввода. Запись и горячие клавиши могут не работать.")},
        {QStringLiteral("stop_all"), QStringLiteral("Остановить все")},
        {QStringLiteral("duplicate"), QStringLiteral("Копировать")},
        {QStringLiteral("cps"), QStringLiteral("До %1 нажатий/с")},
        {QStringLiteral("app_title"), QStringLiteral("Автокликер")},
        {QStringLiteral("update_ready"), QStringLiteral("Обновление готово. Оно установится при закрытии приложения.")},
        {QStringLiteral("profiles_count"), QStringLiteral("Профилей: %1")},
        {QStringLiteral("language"), QStringLiteral("Язык")},
        {QStringLiteral("press_target"), QStringLiteral("Нажмите любую клавишу или кнопку мыши, чтобы выбрать кнопку нажатия...")},
        {QStringLiteral("press_keybind"), QStringLiteral("Нажмите любую клавишу или кнопку мыши, чтобы назначить горячую клавишу...")},
        {QStringLiteral("empty_profiles"), QStringLiteral("Пока нет ни одного профиля.\nНажмите «Добавить профиль», чтобы создать первый.")},
        {QStringLiteral("add_profile"), QStringLiteral("Добавить профиль")},
        {QStringLiteral("footer_hint"), QStringLiteral("Переключение: одно нажатие запускает или останавливает профиль | Удержание: профиль работает, пока клавиша зажата")},
        {QStringLiteral("waiting_input"), QStringLiteral("Ожидание ввода")},
        {QStringLiteral("cancel"), QStringLiteral("Отмена")},
        {QStringLiteral("target_button"), QStringLiteral("Кнопка нажатия:")},
        {QStringLiteral("keybind"), QStringLiteral("Горячая клавиша:")},
        {QStringLiteral("set_target"), QStringLiteral("Выбрать кнопку")},
        {QStringLiteral("set_keybind"), QStringLiteral("Задать клавишу")},
        {QStringLiteral("frequency_sec"), QStringLiteral("Интервал (сек):")},
        {QStringLiteral("min_frequency_sec"), QStringLiteral("Мин. интервал (сек):")},
        {QStringLiteral("max_frequency_sec"), QStringLiteral("Макс. интервал (сек):")},
        {QStringLiteral("random_frequency"), QStringLiteral("Случайно")},
        {QStringLiteral("mode"), QStringLiteral("Режим:")},
        {QStringLiteral("click_method"), QStringLiteral("Куда отправлять ввод:")},
        {QStringLiteral("any_window"), QStringLiteral("Любое окно")},
        {QStringLiteral("pick_window"), QStringLiteral("Выбрать окно")},
        {QStringLiteral("no_window_selected"), QStringLiteral("Окно не выбрано")},
        {QStringLiteral("window_unavailable"), QStringLiteral("Не удалось однозначно определить сохранённое окно или элемент. Откройте его и запустите профиль снова или выберите другое окно.")},
        {QStringLiteral("window_pick_instructions"), QStringLiteral("Наведите курсор на нужное место или элемент внутри окна другого приложения и нажмите F8. Для отмены нажмите Esc.")},
        {QStringLiteral("send_input_details"), QStringLiteral("Отправляет ввод Windows в выбранное активное окно. Клики происходят в текущей позиции курсора.\nПлюсы: работает с большим числом приложений. Автоматически приостанавливается и возобновляется.\nМинусы: окно должно быть активным, а курсор — над ним. Некоторые приложения блокируют имитацию ввода.")},
        {QStringLiteral("post_message_details"), QStringLiteral("Отправляет сообщения мыши или клавиатуры выбранному элементу. Клики происходят в точке, выбранной клавишей F8.\nПлюсы: работает в фоне, не перемещая курсор и не перехватывая фокус.\nМинусы: некоторые приложения игнорируют такие сообщения, особенно при использовании Raw Input.")},
        {QStringLiteral("waiting_for_window"), QStringLiteral("ПАУЗА")},
        {QStringLiteral("input_failed"), QStringLiteral("Не удалось отправить ввод. Проверьте целевое окно и права доступа или выберите окно заново.")},
        {QStringLiteral("toggle"), QStringLiteral("Перекл.")},
        {QStringLiteral("hold"), QStringLiteral("Удерж.")},
        {QStringLiteral("active"), QStringLiteral("ВКЛЮЧЕН")},
        {QStringLiteral("inactive"), QStringLiteral("ВЫКЛЮЧЕН")},
        {QStringLiteral("use_key"), QStringLiteral("Зажмите")},
        {QStringLiteral("stop"), QStringLiteral("Остановить")},
        {QStringLiteral("start"), QStringLiteral("Старт")}
    };
    return translations;
}

const TranslationMap& translationsForLanguage(const QString& languageCode)
{
    if (languageCode == QStringLiteral("ru")) {
        return russianTranslations();
    }
    return englishTranslations();
}
}

TranslationManager::TranslationManager(QObject* parent)
    : QObject(parent)
{
    m_availableLanguages = {
        QVariantMap{
            {QStringLiteral("code"), QStringLiteral("en")},
            {QStringLiteral("name"), QStringLiteral("English")}
        },
        QVariantMap{
            {QStringLiteral("code"), QStringLiteral("ru")},
            {QStringLiteral("name"), QStringLiteral("Русский")}
        }
    };

    QSettings settings;
    const QString storedLanguage = settings.value(QStringLiteral("ui/language"),
                                                  QStringLiteral("ru")).toString();
    m_currentLanguage = storedLanguage == QStringLiteral("en")
        ? QStringLiteral("en")
        : QStringLiteral("ru");
}

QString TranslationManager::currentLanguage() const
{
    return m_currentLanguage;
}

QVariantList TranslationManager::availableLanguages() const
{
    return m_availableLanguages;
}

QString TranslationManager::textFor(const QString& key) const
{
    const TranslationMap& activeTranslations = translationsForLanguage(m_currentLanguage);
    const auto activeIt = activeTranslations.find(key);
    if (activeIt != activeTranslations.end()) {
        return activeIt->second;
    }

    const TranslationMap& fallbackTranslations = englishTranslations();
    const auto fallbackIt = fallbackTranslations.find(key);
    if (fallbackIt != fallbackTranslations.end()) {
        return fallbackIt->second;
    }

    return key;
}

void TranslationManager::setLanguage(const QString& languageCode)
{
    const QString normalizedLanguage = languageCode == QStringLiteral("ru")
        ? QStringLiteral("ru")
        : QStringLiteral("en");

    if (m_currentLanguage == normalizedLanguage) {
        return;
    }

    m_currentLanguage = normalizedLanguage;

    QSettings settings;
    settings.setValue(QStringLiteral("ui/language"), m_currentLanguage);

    emit currentLanguageChanged();
}
