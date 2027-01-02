#ifndef XINCHENPROFILES_H
#define XINCHENPROFILES_H

#include <QString>

int xinchenProfileCount();
QString xinchenBoardName(int projectId);
QString xinchenBoardProfileDisplayName(int projectId);
int detectXinchenProjectId(const QString &normalizedIdentity);

#endif // XINCHENPROFILES_H
