# Вклад участников и порядок пушей

MVP v0.1.0 написан целиком, но в репозиторий его заливает команда: каждый участник коммитит и пушит файлы своей зоны из своего аккаунта. Так история Git показывает реальное распределение работы, а этот документ служит описанием вклада.

## Кто за что отвечает

| Участник | Зона | Модули MVP |
|---|---|---|
| Участник 1 | UI/UX, главное окно, интеграция | `MainWindow`, `DashboardWidget`, `TransactionsWidget`, `TransactionTableModel`, `TransactionDialog`, `StatCard`, тема QSS и иконки, `main.cpp`, CMake, документы, скрипт упаковки |
| Участник 2 | Модели и финансовая логика | `Transaction`, `Category`, `Budget`, `FinanceData`, `Period`, деньги в копейках (`money`), категории по умолчанию, `FinanceService` |
| Участник 3 | Аналитика и графика | `AnalyticsService`, `DonutChartWidget`, `PeriodSelector`, `AnalyticsWidget`, `BudgetsWidget`, `BudgetDialog` |
| Участник 4 | Хранение, фильтры, тесты, CI | `FinanceRepository`, `FilterEngine`, `FilterCriteria`, демо-данные, GitHub Actions |

Тесты пушит автор модуля вместе с модулем. Точный список файлов каждого участника задаёт функция `owned_paths` в `scripts/pack-team-archives.sh`.

## Как залить MVP

### 1. Владелец папки с MVP собирает архивы

```bash
scripts/pack-team-archives.sh
```

Скрипт проверяет, что каждый файл принадлежит ровно одному участнику, и кладёт в `dist/` четыре архива: `moneyflow-participant-1.zip` … `moneyflow-participant-4.zip`. Если у файла нет владельца или их несколько, архивы не создаются. Отправьте каждому участнику его архив.

### 2. Каждый участник настраивает Git

```bash
git config --global user.name "Имя Фамилия"
git config --global user.email "почта-из-github@example.com"
git clone https://github.com/Jkey198/money-flow.git
```

Почта должна совпадать с почтой GitHub-аккаунта, иначе GitHub не засчитает коммит.

Владелец папки с MVP может не клонировать репозиторий и закоммитить свою часть прямо в этой папке. Добавлять нужно только файлы из своего архива: `git add -A` здесь захватит код всех участников.

```bash
zipinfo -1 dist/moneyflow-participant-N.zip | git add --pathspec-from-file=-
git status                 # в «Changes to be committed» только ваши файлы
```

Дальше выполните `git commit` и `git push`, как в шаге 3.

### 3. Участники пушат по очереди: 1 → 2 → 3 → 4

Следующий участник начинает, когда предыдущий запушил. В папке своего клона:

```bash
git pull
unzip -o ~/Downloads/moneyflow-participant-N.zip -d .
git status                 # в списке только файлы из вашего архива
git add -A
git commit -m "<сообщение из таблицы>"
git push
```

На Windows распакуйте архив в папку клона через «Извлечь всё», дальше выполните те же команды Git.

| Участник | Сообщение коммита |
|---|---|
| 1 | `feat: add build setup, theme, main window, dashboard and operations pages` |
| 2 | `feat: add domain models, kopeck money type and FinanceService` |
| 3 | `feat: add analytics service, donut chart, analytics and budgets pages` |
| 4 | `feat: add JSON repository, filter engine, demo data and CI` |

Если `git push` отклонён, значит, кто-то запушил раньше вас. Выполните `git pull --rebase` и `git push` ещё раз: файлы у всех разные, конфликтов не будет.

Промежуточные коммиты по отдельности не собираются, потому что ядру нужны файлы всех четырёх участников. CI приходит в архиве участника 4, поэтому первый прогон GitHub Actions идёт по полному дереву. После пуша участника 4 проверьте, что оба задания (`ubuntu-24.04`, `macos-14`) зелёные, и поставьте тег:

```bash
git pull
git tag -a v0.1.0-mvp -m "MoneyFlow MVP"
git push origin v0.1.0-mvp
```

### 4. Владелец папки с MVP переходит на файлы из репозитория

В папке с MVP все файлы неотслеживаемые, поэтому `git pull` в ней не сработает. Когда все четверо запушили, сравните папку с репозиторием:

```bash
git fetch
rm -rf /tmp/mf-check && mkdir /tmp/mf-check
git archive origin/main | tar -x -C /tmp/mf-check
diff -rq /tmp/mf-check . -x .git -x build -x 'build-*' -x graphify-out -x .claude -x dist -x .DS_Store
```

Пустой вывод значит, что в репозиторий попало всё. Тогда переключите папку на коммиты из репозитория:

```bash
git reset --hard origin/main
```

Команда заменит неотслеживаемые копии закоммиченными файлами. Папки `build`, `dist`, `graphify-out` и `.claude` останутся на месте. Если `diff` что-то вывел, не выполняйте `reset`: сначала выясните, какой файл не попал в архивы.

## Объём вклада в MVP

Подсчёт по файлам C++ (код и тесты) на момент v0.1.0:

| Участник | Файлов C++ | Строк C++ | Кроме C++ |
|---|---:|---:|---|
| Участник 1 | 14 | 1778 | CMake, тема QSS, иконки, документы, скриншоты, скрипт упаковки |
| Участник 2 | 14 | 1039 | согласование моделей и JSON-схемы |
| Участник 3 | 13 | 1448 | палитра категорий, проверенная на дальтонизм |
| Участник 4 | 7 | 964 | демо-данные, GitHub Actions |

Дальнейшая работа идёт через ветки и PR, задачи по неделям расписаны в [development-plan.md](development-plan.md).

## Итерация 2: доработки после MVP

Те же правила, но порядок пушей **любой**. Каждый файл меняет ровно один участник, а код каждого архива опирается только на то, что уже есть в `main` (MVP), и на файлы того же архива. Любой архив отдельно собирается и проходит тесты, так проверено на чистом клоне для каждого архива и для всех четырёх вместе.

### Кто что сделал

| Участник | Что сделано | Файлы |
|---|---|---|
| 1 | Экспорт всех операций в CSV (`;`, десятичная запятая, UTF-8 с BOM, защита от формул), порядок Tab и Esc/Enter в форме операции, архивы по изменённым файлам, документы и отчёт | `services/csv-exporter.*`, `ui/main-window.*`, `ui/transaction-dialog.cpp`, `tests/test-csv-exporter.cpp`, `scripts/pack-team-archives.sh`, `docs/`, `report-week.md` |
| 2 | Начальный остаток: `FinanceService::setOpeningBalance`, кнопка на Обзоре, ввод с отрицательными значениями | `services/finance-service.*`, `ui/dashboard-widget.*`, `tests/test-finance-service.cpp` |
| 3 | `AnalyticsService::monthlyTotals`, график `TrendChartWidget` за 6 месяцев, копирование лимитов с прошлого месяца, отдельный цвет сегмента «Другое» | `services/analytics-service.*`, `ui/widgets/trend-chart-widget.*`, `ui/analytics-widget.*`, `ui/budgets-widget.*`, `tests/test-analytics-service.cpp` |
| 4 | Текстовые команды (`CommandParser`, `CommandBar`), фильтр по сумме в `FilterCriteria`, `FilterEngine` и панели фильтров, CI на Ubuntu и macOS | `services/command-parser.*`, `services/filter-*`, `ui/widgets/command-bar.*`, `ui/transactions-widget.*`, `resources/styles/dark.qss`, `tests/test-command-parser.cpp`, `tests/test-filter-engine.cpp`, `.github/workflows/ci.yml` |

### Как залить

Владелец папки с изменениями собирает архивы (скрипт берёт изменённые и новые файлы, личные `doc.md` и `doc-easy.md` пропускает):

```bash
scripts/pack-team-archives.sh
```

Каждый участник, в любое время:

```bash
git pull
unzip -o ~/Downloads/moneyflow-participant-N.zip -d .
git status                 # только файлы из вашего архива
git add -A
git commit -m "<сообщение из таблицы>"
git push                   # отклонён: git pull --rebase && git push
```

| Участник | Сообщение коммита |
|---|---|
| 1 | `feat: add CSV export, dialog tab order and changed-files packing` |
| 2 | `feat: add editable opening balance` |
| 3 | `feat: add six-month trend chart, budget copying and distinct other-slice color` |
| 4 | `feat: restore text commands, add amount filter and CI` |

Владелец папки с изменениями не клонирует заново, а коммитит только файлы своего архива:

```bash
zipinfo -1 dist/moneyflow-participant-1.zip | git add --pathspec-from-file=-
git status                 # в «Changes to be committed» только ваши файлы
git commit -m "feat: add CSV export, dialog tab order and changed-files packing"
git push
```

Когда запушат все четверо, сверьте папку с репозиторием: `git fetch` и пустой `git diff origin/main`. Если различий нет, переключите папку на коммиты из репозитория командой `git reset --hard origin/main`. Неотслеживаемые `doc.md` и `doc-easy.md` останутся на месте.

После заливки проверьте на `main`, что оба задания CI (`ubuntu-24.04`, `macos-14`) зелёные.
