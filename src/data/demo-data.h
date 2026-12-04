#pragma once

#include <QDate>

#include "domain/finance-data.h"

// Demo data is stored for fixed months. This moves it so that its latest month becomes the
// month of `today`: operations of that month are squeezed into days 1..today, earlier months
// keep their day numbers, and budgets move together with their month.
FinanceData alignDemoDataToToday(FinanceData data, const QDate& today);
