#include <QFileInfo>
#include <QDir>
#include <QUrl>
#include <QProcess>
#include <QSettings>
#include <QRegularExpression>
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <iostream>
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>

static QVariantMap inspect(const QString &input) {
    QString path = input.trimmed();
    if (path.startsWith("file:")) path = QUrl(path).toLocalFile();
    QFileInfo file(path);
    if (file.suffix().compare("url", Qt::CaseInsensitive) == 0 && file.isFile()) {
        QSettings shortcut(file.absoluteFilePath(), QSettings::IniFormat);
        path = shortcut.value("InternetShortcut/URL").toString().trimmed();
        if (!path.startsWith("steam:", Qt::CaseInsensitive))
            return {{"error", QStringLiteral("Bu internet kısayolu bir Steam oyun bağlantısı içermiyor.")}};
    }
    if (path.startsWith("steam:", Qt::CaseInsensitive)) {
        static const QRegularExpression steamGame("^steam://rungameid/([1-9][0-9]{0,19})/?$", QRegularExpression::CaseInsensitiveOption);
        const auto match = steamGame.match(path);
        bool validId = false;
        match.captured(1).toULongLong(&validId);
        if (!match.hasMatch() || !validId)
            return {{"error", QStringLiteral("Geçerli bir steam://rungameid/oyun_kimliği bağlantısı girin.")}};
        return {{"executable_path", "steam://rungameid/" + match.captured(1)},
                {"arguments", ""}, {"working_directory", ""}, {"source_type", "steam"}};
    }
    QString arguments, workingDirectory;
    if (file.suffix().compare("lnk", Qt::CaseInsensitive) == 0 && file.isFile()) {
        const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        IShellLinkW *link = nullptr;
        IPersistFile *persist = nullptr;
        HRESULT result = CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&link));
        if (SUCCEEDED(result)) result = link->QueryInterface(IID_PPV_ARGS(&persist));
        if (SUCCEEDED(result)) result = persist->Load(reinterpret_cast<LPCWSTR>(file.absoluteFilePath().utf16()), STGM_READ);
        wchar_t target[32768] = {}, args[32768] = {}, directory[32768] = {};
        if (SUCCEEDED(result)) {
            result = link->GetPath(target, 32768, nullptr, SLGP_RAWPATH);
            link->GetArguments(args, 32768);
            link->GetWorkingDirectory(directory, 32768);
        }
        if (persist) persist->Release();
        if (link) link->Release();
        if (SUCCEEDED(initialized)) CoUninitialize();
        if (FAILED(result) || !target[0]) return {{"error", QStringLiteral("Kısayolun hedefi okunamadı.")}};
        file.setFile(QString::fromWCharArray(target));
        arguments = QString::fromWCharArray(args);
        workingDirectory = QString::fromWCharArray(directory);
    }
    if (!file.isAbsolute() || !file.isFile() || file.suffix().compare("exe", Qt::CaseInsensitive) != 0)
        return {{"error", QStringLiteral("EXE, EXE kısayolu veya Steam oyun kısayolu (.url) seçin.")}};
    if (workingDirectory.isEmpty()) workingDirectory = file.absolutePath();
    return {{"executable_path", file.absoluteFilePath()}, {"arguments", arguments}, {"working_directory", workingDirectory}};
}

static QVariantMap launch(const QJsonObject &params) {
    const auto source = inspect(params["path"].toString());
    if (source.contains("error")) return source;
    const auto target = source.value("executable_path").toString();
    const auto args = params["arguments"].toString(source.value("arguments").toString());
    auto cwd = params["working_directory"].toString();
    if (cwd.isEmpty()) cwd = source.value("working_directory").toString();
    if (source.value("source_type") == "steam") {
        if (!args.isEmpty() || !cwd.isEmpty())
            return {{"error", QStringLiteral("Steam başlatma seçeneklerini Steam üzerinden ayarlayın.")}};
        const auto status = ShellExecuteW(nullptr, L"open", reinterpret_cast<LPCWSTR>(target.utf16()),
                                          nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(status) <= 32)
            return {{"error", QStringLiteral("Steam açılamadı. Steam kurulumunu kontrol edin.")}};
    } else {
        if (!QDir::isAbsolutePath(cwd) || !QFileInfo(cwd).isDir())
            return {{"error", QStringLiteral("Çalışma klasörü geçersiz.")}};
        QProcess game;
        game.setProgram(target);
        game.setNativeArguments(args);
        game.setWorkingDirectory(cwd);
        game.setStandardInputFile(QProcess::nullDevice());
        game.setStandardOutputFile(QProcess::nullDevice());
        game.setStandardErrorFile(QProcess::nullDevice());
        qint64 pid = 0;
        if (!game.startDetached(&pid))
            return {{"error", QStringLiteral("Oyun başlatılamadı. ") + game.errorString()}};
        return {{"launched", true}, {"pid", pid}};
    }
    return {{"launched", true}};
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    std::string line;
    if (!std::getline(std::cin, line) || line.size() > 1024*1024) return 1;
    const auto request = QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
    const auto method = request["method"].toString();
    const auto params = request["params"].toObject();
    QJsonObject reply{{"jsonrpc","2.0"},{"id",request["id"]}};
    if (request["jsonrpc"] != "2.0" || !request["id"].isDouble())
        reply["error"] = QJsonObject{{"code",-32600},{"message","Invalid request"}};
    else if (method == "initialize")
        reply["result"] = QJsonObject{{"apiVersion",1},{"platform","local"}};
    else if (method == "inspect")
        reply["result"] = QJsonObject::fromVariantMap(inspect(params["path"].toString()));
    else if (method == "launch")
        reply["result"] = QJsonObject::fromVariantMap(launch(params));
    else
        reply["error"] = QJsonObject{{"code",-32601},{"message","Unknown method"}};
    std::cout << QJsonDocument(reply).toJson(QJsonDocument::Compact).constData() << std::endl;
}
