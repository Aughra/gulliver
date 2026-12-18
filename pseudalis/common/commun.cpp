// Copyright (C) 2026  papy cyber
// License: Boost Software License   See LICENSE.txt for the full license.

#include "commun.h"

namespace gulliver::pseudalis
{

    log_file& journal()
    {
        static log_file f;
        return f;
    }

}
