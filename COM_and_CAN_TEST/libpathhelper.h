#ifndef LIBPATHHELPER_H
#define LIBPATHHELPER_H

#include <QString>
#include <QStringList>
#include <QCoreApplication>
#include <QFileInfo>
#include <QDir>
#include <QProcessEnvironment>

inline void appendUniqueSearchPath(QStringList &paths, const QString &path)
{
    if (path.isEmpty())
        return;
    const QString cleanPath = QDir::cleanPath(path);
    if (!paths.contains(cleanPath))
        paths.append(cleanPath);
}

inline QString appImageDirectory()
{
    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QString appImagePath = env.value("APPIMAGE").trimmed();

    // 某些启动器或 extract-and-run 场景可能只保留 APPDIR/ARGV0。
    if (appImagePath.isEmpty() && !env.value("APPDIR").trimmed().isEmpty()) {
        QString argv0 = env.value("ARGV0").trimmed();
        if (argv0.isEmpty() && QCoreApplication::instance() != nullptr) {
            const QStringList arguments = QCoreApplication::arguments();
            if (!arguments.isEmpty())
                argv0 = arguments.first();
        }
        if (!argv0.isEmpty()) {
            const QFileInfo info(argv0);
            if (info.isAbsolute() || info.exists())
                appImagePath = info.absoluteFilePath();
        }
    }

    if (appImagePath.isEmpty())
        return QString();
    return QFileInfo(appImagePath).absoluteDir().absolutePath();
}

// 获取搜索路径列表。每个根目录都先搜索目录本身，再搜索子目录，
// 保证与 AppImage/可执行文件放在同一目录的库具有最高优先级。
inline QStringList getLibSearchPaths(const QString &subDir = QString())
{
    QStringList paths;

    // 1. AppImage 所在目录
    const QString appImageDir = appImageDirectory();
    if (!appImageDir.isEmpty()) {
        appendUniqueSearchPath(paths, appImageDir);
        if (!subDir.isEmpty())
            appendUniqueSearchPath(paths, appImageDir + "/" + subDir);
    }

    // 2. 应用程序所在目录
    if (QCoreApplication::instance() != nullptr) {
        const QString appDir = QCoreApplication::applicationDirPath();
        appendUniqueSearchPath(paths, appDir);
        if (!subDir.isEmpty())
            appendUniqueSearchPath(paths, appDir + "/" + subDir);
    }

    // 3. 当前工作目录
    const QString currentDir = QDir::currentPath();
    appendUniqueSearchPath(paths, currentDir);
    if (!subDir.isEmpty())
        appendUniqueSearchPath(paths, currentDir + "/" + subDir);

    return paths;
}

// 在多个路径中查找指定文件，返回第一个找到的完整路径
inline QString findLibFile(const QString &fileName, const QString &subDir = QString())
{
    QStringList paths = getLibSearchPaths(subDir);
    for (const QString &path : paths) {
        QString fullPath = path + "/" + fileName;
        if (QFileInfo::exists(fullPath))
            return QFileInfo(fullPath).absoluteFilePath();
    }
    return QString();
}

#endif // LIBPATHHELPER_H
