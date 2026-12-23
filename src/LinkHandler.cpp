#include "LinkHandler.h"
#include "NoteGroupManager.h"
#include "NoteWidget.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QFileInfo>
#include <QDir>
#include <QMenu>
#include <QMessageBox>
#include <QUrl>

namespace {
bool webPrefix(QStringView text)
{
    return text.startsWith(u"https://", Qt::CaseInsensitive)
        || text.startsWith(u"http://", Qt::CaseInsensitive);
}

bool boundary(QChar ch)
{
    return ch.isSpace() || ch.category() == QChar::Other_Control ||
           QStringLiteral("<>\"\\`“”‘’«»").contains(ch);
}
}

bool LinkHandler::valid(QStringView address)
{
    if (!webPrefix(address))
        return false;
    int balance = 0;
    for (const auto ch : address) {
        if (boundary(ch) || ch.category() == QChar::Other_Format)
            return false;
        if (ch == '(')
            ++balance;
        if (ch == ')' && --balance < 0)
            return false;
    }
    const QUrl url(address.toString(), QUrl::StrictMode);
    return balance == 0 && url.isValid() && !url.host().isEmpty()
        && !url.authority().contains('@') && (url.scheme() == "https" || url.scheme() == "http");
}

QString LinkHandler::localPath(QStringView address)
{
    if (!address.startsWith(u"file:///", Qt::CaseInsensitive))
        return {};
    const QUrl url(address.toString().replace(" ", "%20"), QUrl::StrictMode);
    if (!url.isValid() || !url.authority().isEmpty() || url.hasQuery() || url.hasFragment())
        return {};
    const QString path = url.toLocalFile();
    if (!QDir::isAbsolutePath(path) || path.startsWith("//") || path.contains('\\'))
        return {};
    for (const auto ch : path)
        if (ch.category() == QChar::Other_Control || ch == QChar::ReplacementCharacter)
            return {};
    return path;
}

QString LinkHandler::localError(const QString& path)
{
    const QFileInfo info(path);
    if (!info.exists())
        return QCoreApplication::translate("LinkHandler", "The destination does not exist or is unavailable.");
    if (info.isDir())
        return {};
    static const QStringList blocked = {
        "desktop", "appimage", "exe", "com", "bat", "cmd", "msi", "scr", "lnk",
        "sh", "bash", "zsh", "fish", "ps1", "vbs", "js", "py", "pl", "jar", "run"
    };
    if (!info.isFile() || info.isExecutable()
        || blocked.contains(info.suffix().toLower())
        || blocked.contains(QFileInfo(info.canonicalFilePath()).suffix().toLower()))
        return QCoreApplication::translate("LinkHandler", "Executables, scripts and special files cannot be opened.");
    return {};
}

bool LinkHandler::internal(QStringView address)
{
    if (address.startsWith(u"note-title:"))
        return true;
    if (!address.startsWith(u"note://") || address.size() != 43)
        return false;
    const QUuid uuid(address.mid(7).toString());
    return !uuid.isNull() && uuid.toString(QUuid::WithoutBraces) == address.mid(7);
}

QString LinkHandler::markdown(QString label, const QString& address)
{
    label.replace("\\", "\\\\").replace("[", "\\[").replace("]", "\\]");
    return "[" + label + "](" + address + ")";
}

TextLink LinkHandler::parseAt(QStringView line, int pos)
{
    if (pos < 0 || pos >= line.size())
        return {};
    if (line.mid(pos, 2) == u"[[") {
        const int end = line.indexOf(u"]]", pos + 2);
        if (end < 0)
            return {};
        const auto title = line.mid(pos + 2, end - pos - 2).toString();
        if (title.trimmed().isEmpty() || title.contains('[') || title.contains(']'))
            return {};
        return {pos, end + 2, title, "note-title:" + title.trimmed(), false, true};
    }
    const bool automatic = line[pos] != '[';
    int address = pos;
    QString label;
    if (!automatic) {
        if (pos && line[pos - 1] == '!')
            return {};
        int i = pos + 1;
        for (; i < line.size() && line[i] != ']'; ++i) {
            if (line[i] == '[')
                return {};
            if (line[i] == '\\' && i + 1 < line.size() && QStringLiteral("[]\\").contains(line[i + 1]))
                ++i;
            label += line[i];
        }
        if (label.trimmed().isEmpty() || i + 1 >= line.size() || line[i + 1] != '(')
            return {};
        address = i + 2;
    } else if (pos && (line[pos - 1].isLetterOrNumber() || line[pos - 1] == '\\'
                       || line[pos - 1] == '/')) {
        return {};
    }
    if (!automatic && line.mid(address, 7) == u"note://") {
        const int end = line.indexOf(')', address);
        if (end >= 0 && internal(line.mid(address, end - address)))
            return {pos, end + 1, label, line.mid(address, end - address).toString()};
        return {};
    }
    const bool local = !automatic && line.mid(address).startsWith(u"file:///", Qt::CaseInsensitive);
    if (!local && !webPrefix(line.mid(address)))
        return {};

    int end = address;
    int depth = 0;
    for (; end < line.size() && (local || !boundary(line[end])); ++end) {
        if (line[end] == '(')
            ++depth;
        if (line[end] == ')' && --depth < 0)
            break;
    }
    if (automatic) {
        while (end > address && QStringLiteral(".,;:!?'*").contains(line[end - 1]))
            --end;
        if (end > address && line[end - 1] == ']' && !line.mid(address, end - address).contains('['))
            --end;
        // Keep paired Markdown delimiters outside the destination. A query
        // ending in "==" is valid when there is no opening highlight.
        if (pos >= 2) {
            const auto prefix = line.mid(pos - 2, 2);
            if ((prefix == u"==" || prefix == u"~~" || prefix == u"__")
                && line.mid(address, end - address).endsWith(prefix))
                end -= 2;
        }
    } else if (end == line.size() || line[end] != ')') {
        return {};
    }
    const auto url = line.mid(address, end - address);
    if (local ? localPath(url).isEmpty() : !valid(url))
        return {};
    return {pos, end + (automatic ? 0 : 1), automatic ? url.toString() : label, url.toString(), automatic};
}

void LinkHandler::open(QWidget* parent, const QString& address, NoteGroupManager* groups)
{
    if (internal(address)) {
        const int id = groups ? groups->resolve(address) : 0;
        if (id)
            groups->follow(id);
        else
            QMessageBox::information(parent, QCoreApplication::translate("LinkHandler", "Note link"),
                QCoreApplication::translate("LinkHandler", "This link does not identify a single note. Press Ctrl+K to choose another note."));
        return;
    }
    const auto path = localPath(address);
    if (!path.isEmpty()) {
        const auto error = localError(path);
        if (!error.isEmpty())
            QMessageBox::warning(parent, QCoreApplication::translate("LinkHandler", "Local link"), error);
        else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
            QMessageBox::warning(parent, QCoreApplication::translate("LinkHandler", "Local link"), QCoreApplication::translate("LinkHandler", "Could not open the destination."));
        return;
    }
    if (!valid(address) || !QDesktopServices::openUrl(QUrl(address, QUrl::StrictMode)))
        QMessageBox::warning(parent, QCoreApplication::translate("LinkHandler", "Hyperlink"), QCoreApplication::translate("LinkHandler", "Could not open the web address."));
}

void LinkHandler::addActions(QMenu* menu, QWidget* parent, const QString& address, NoteGroupManager* groups)
{
    const auto path = localPath(address);
    const QString action = internal(address) ? QCoreApplication::translate("LinkHandler", "Open note") : path.isEmpty() ? QCoreApplication::translate("LinkHandler", "Open link")
        : QFileInfo(path).isDir() ? QCoreApplication::translate("LinkHandler", "Open folder") : QCoreApplication::translate("LinkHandler", "Open file");
    menu->addAction(action, parent,
                    [parent, address, groups] { open(parent, address, groups); });
    menu->addAction(QCoreApplication::translate("LinkHandler", "Copy address"), parent, [address] {
        QApplication::clipboard()->setText(address);
    });
}

QString LinkHandler::tooltip(const QString& address, const NoteGroupManager* groups)
{
    if (internal(address)) {
        const auto* target = groups ? groups->window(groups->resolve(address)) : nullptr;
        if (!target)
            return QCoreApplication::translate("LinkHandler", "Missing or ambiguous destination · Press Ctrl+K to select a note");
        return QCoreApplication::translate("LinkHandler", "<qt>Open note · %1 (#%2)</qt>")
            .arg(target->data().title.toHtmlEscaped(), QString::number(target->id()));
    }
    const auto path = localPath(address);
    if (!path.isEmpty())
        return QCoreApplication::translate("LinkHandler", "<qt>Local destination · %1</qt>").arg(path.toHtmlEscaped());
    return address.isEmpty() ? QString() : "<qt>" + address.toHtmlEscaped() + "</qt>";
}
