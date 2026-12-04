#!/usr/bin/env bash
# Packs each participant's MVP files into a zip that they unpack into their own
# clone, commit and push. Run from the folder that holds the untracked MVP files.
# Fails before packing if any untracked file has no owner or more than one.
set -euo pipefail

PARTICIPANTS=4
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out_dir="$repo_root/dist"
# Global: the EXIT trap runs after main() has returned
lists_dir=""

# Paths owned by participant $1; a directory covers everything below it.
# Keep in sync with the ownership table in docs/contributions.md.
owned_paths() {
  case "$1" in
    1)
      printf '%s\n' \
        .clang-format .editorconfig .gitignore CMakeLists.txt \
        docs resources scripts/pack-team-archives.sh \
        src/main.cpp src/ui/theme.h \
        src/ui/main-window.h src/ui/main-window.cpp \
        src/ui/dashboard-widget.h src/ui/dashboard-widget.cpp \
        src/ui/transactions-widget.h src/ui/transactions-widget.cpp \
        src/ui/transaction-table-model.h src/ui/transaction-table-model.cpp \
        src/ui/transaction-dialog.h src/ui/transaction-dialog.cpp \
        src/ui/widgets/stat-card.h src/ui/widgets/stat-card.cpp
      ;;
    2)
      printf '%s\n' \
        src/domain \
        src/services/finance-service.h src/services/finance-service.cpp \
        tests/test-money.cpp tests/test-finance-service.cpp
      ;;
    3)
      printf '%s\n' \
        src/services/analytics-service.h src/services/analytics-service.cpp \
        src/ui/widgets/donut-chart-widget.h src/ui/widgets/donut-chart-widget.cpp \
        src/ui/widgets/period-selector.h src/ui/widgets/period-selector.cpp \
        src/ui/analytics-widget.h src/ui/analytics-widget.cpp \
        src/ui/budgets-widget.h src/ui/budgets-widget.cpp \
        src/ui/budget-dialog.h src/ui/budget-dialog.cpp \
        tests/test-analytics-service.cpp
      ;;
    4)
      # CI goes last, so its first run sees the complete tree
      printf '%s\n' \
        src/data \
        src/services/filter-criteria.h \
        src/services/filter-engine.h src/services/filter-engine.cpp \
        tests/test-finance-repository.cpp tests/test-filter-engine.cpp \
        tests/test-demo-data.cpp examples .github
      ;;
  esac
}

# Prints the number of every participant whose paths cover file $1
owners_of() {
  local file="$1" participant path
  for ((participant = 1; participant <= PARTICIPANTS; ++participant)); do
    while IFS= read -r path; do
      if [[ "$file" == "$path" || "$file" == "$path"/* ]]; then
        echo "$participant"
        break
      fi
    done < <(owned_paths "$participant")
  done
}

main() {
  cd "$repo_root"
  if ! command -v zip > /dev/null; then
    echo "Не найдена утилита zip" >&2
    exit 1
  fi

  local untracked
  untracked="$(git ls-files --others --exclude-standard)"
  if [[ -z "$untracked" ]]; then
    echo "Неотслеживаемых файлов нет: упаковывать нечего" >&2
    exit 1
  fi

  lists_dir="$(mktemp -d)"
  trap 'rm -rf "$lists_dir"' EXIT

  local errors=0 file owners owner_count participant path
  while IFS= read -r file; do
    owners="$(owners_of "$file")"
    owner_count="$(printf '%s' "$owners" | grep -c . || true)"
    if [[ "$owner_count" -eq 0 ]]; then
      echo "Нет владельца: $file" >&2
      errors=$((errors + 1))
    elif [[ "$owner_count" -gt 1 ]]; then
      echo "Несколько владельцев ($(echo $owners)): $file" >&2
      errors=$((errors + 1))
    else
      echo "$file" >> "$lists_dir/$owners.txt"
    fi
  done <<< "$untracked"

  # A path that matches nothing is a typo or a file that was renamed
  for ((participant = 1; participant <= PARTICIPANTS; ++participant)); do
    while IFS= read -r path; do
      if [[ ! -e "$path" ]]; then
        echo "Участник $participant: путь не найден: $path" >&2
        errors=$((errors + 1))
      fi
    done < <(owned_paths "$participant")
  done

  if [[ "$errors" -gt 0 ]]; then
    echo "Архивы не созданы, ошибок: $errors. Исправьте owned_paths()" >&2
    exit 1
  fi

  mkdir -p "$out_dir"
  rm -f "$out_dir"/moneyflow-participant-*.zip
  local archive
  for ((participant = 1; participant <= PARTICIPANTS; ++participant)); do
    archive="$out_dir/moneyflow-participant-$participant.zip"
    if [[ ! -s "$lists_dir/$participant.txt" ]]; then
      echo "Участник $participant: файлов нет, архив пропущен"
      continue
    fi
    zip -q -X "$archive" -@ < "$lists_dir/$participant.txt"
    printf "Участник %d: %3d файлов → %s\n" "$participant" \
      "$(wc -l < "$lists_dir/$participant.txt")" "${archive#"$repo_root"/}"
  done

  echo
  echo "Порядок пушей: участник 1 → 2 → 3 → 4. Шаги для каждого: docs/contributions.md"
}

main "$@"
