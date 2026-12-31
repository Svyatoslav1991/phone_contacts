import QtQuick 2.15
import QtQuick.Controls 2.15

TextField {
    id: field
    inputMethodHints: Qt.ImhDialableCharactersOnly

    function loadNumber(number, rule) {
        // Сначала выбираем маску, затем заполняем поле. Старый номер
        // с неверным для страны префиксом тоже должен быть виден целиком.
        const prefix = number.length ? number.split("-")[0] : rule.prefixes[0]
        inputMask = prefix.length === 3 ? "+99-999-999-99-99;_" : "+9-999-999-99-99;_"
        text = number
        cursorPosition = 1
    }

    function changeCountry(rule) {
        const old = displayText
        const separator = old.indexOf("-")
        const prefix = old.slice(0, separator)
        if (rule.prefixes.indexOf(prefix) >= 0)
            return
        const tail = separator >= 0 ? old.slice(separator) : ""
        loadNumber(rule.prefixes[0] + tail, rule)
        cursorPosition = rule.prefixes[0].length + 1
    }
}