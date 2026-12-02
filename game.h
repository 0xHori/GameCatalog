#pragma once

#include <QString>

struct Game
{
    int id = 0;
    QString title;
    QString genre;
    int rating = 0;
    bool finished = false;
};