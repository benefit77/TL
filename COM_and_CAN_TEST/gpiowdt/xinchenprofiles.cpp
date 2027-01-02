#include "xinchenprofiles.h"

#include <QStringList>

namespace {

/*
 * Order and values mirror PROJECT_IDENT in the vendor's libIoPort.h.
 */
const char *const kXinchenBoardNames[] = {
    "ITX19D",
    "ITX40D",
    "ITX37U",
    "ITX45U",
    "ITX67U",
    "ITX108U",
    "R194",
    "EPIC45P",
    "NUC42D",
    "RUT40R",
    "ITX54U",
    "ITX86YS",
    "ITXTL68",
    "EPIC19P",
    "K900",
    "NUC54D",
    "YCJ6412",
    "NUC18D",
    "NUC19D",
    "ITX810U",
    "EPIC40P",
    "YCH2L6C",
    "VB5330",
    "GK0045",
    "ITX60D",
    "NUC62R",
    "CWX86P4",
    "ITX86M",
    "EPIC54P",
    "MN0045",
    "NUC42R",
    "EPIC37P",
    "GYPAD19",
    "PPC4500",
    "ITX310D",
    "ITX310P",
    "ITX110U"
};

const int kXinchenProfileCount =
        int(sizeof(kXinchenBoardNames) / sizeof(kXinchenBoardNames[0]));

} // namespace

int xinchenProfileCount()
{
    return kXinchenProfileCount;
}

QString xinchenBoardName(int projectId)
{
    if (projectId < 0 || projectId >= kXinchenProfileCount) {
        return QString();
    }
    return QString::fromLatin1(kXinchenBoardNames[projectId]);
}

QString xinchenBoardProfileDisplayName(int projectId)
{
    const QString name = xinchenBoardName(projectId);
    return name.isEmpty()
            ? QString()
            : QStringLiteral("[芯辰] %1").arg(name);
}

int detectXinchenProjectId(const QString &normalizedIdentity)
{
    const QString identity = normalizedIdentity.toUpper();
    for (int projectId = 0; projectId < kXinchenProfileCount; ++projectId) {
        const QString name = xinchenBoardName(projectId).toUpper();
        if (!name.isEmpty() && identity.contains(name)) {
            return projectId;
        }
    }
    return -1;
}
