#!/usr/bin/env bash
# Packs each participant's changed files (modified and new) into a zip that they unpack
# into their own up-to-date clone, commit and push, in any order.
# Fails before packing if any changed file has no owner or more than one.
set -euo pipefail

PARTICIPANTS=4
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
out_dir="$repo_root/dist"
# Global: the EXIT trap runs after main() has returned
lists_dir=""

# Paths owned by participant $1 in the current iteration; a directory covers everything
# below it. Keep in sync with the iteration table in docs/contributions.md.
# Every file has exactly one owner and no archive depends on another one, so the
# participants can push in any order.
owned_paths() {
  case "$1" in
    1)
      printf '%s\n' \
        scripts/pack-team-archives.sh docs report-week.md \
        src/ui/main-window.h src/ui/main-window.cpp \
        src/ui/transaction-dialog.cpp \
        src/services/csv-exporter.h src/services/csv-exporter.cpp \
        tests/test-csv-exporter.cpp
      ;;
    2)
      printf '%s\n' \
        src/services/finance-service.h src/services/finance-service.cpp \
        src/ui/dashboard-widget.h src/ui/dashboard-widget.cpp \
        tests/test-finance-service.cpp
      ;;
    3)
      printf '%s\n' \
        src/services/analytics-service.h src/services/analytics-service.cpp \
        src/ui/analytics-widget.h src/ui/analytics-widget.cpp \
        src/ui/budgets-widget.h src/ui/budgets-widget.cpp \
        src/ui/widgets/trend-chart-widget.h src/ui/widgets/trend-chart-widget.cpp \
        tests/test-analytics-service.cpp
      ;;
    4)
      printf '%s\n' \
        src/services/command-parser.h src/services/command-parser.cpp \
        src/services/filter-criteria.h \
        src/services/filter-engine.h src/services/filter-engine.cpp \
        src/ui/transactions-widget.h src/ui/transactions-widget.cpp \
        src/ui/widgets/command-bar.h src/ui/widgets/command-bar.cpp \
        resources/styles/dark.qss \
        tests/test-command-parser.cpp tests/test-filter-engine.cpp \
        .github
      ;;
  esac
}

# Personal notes that must never reach an archive
is_ignored() {
  case "$1" in
    doc.md | doc-easy.md) return 0 ;;
    *) return 1 ;;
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

  # Modified and new files; deleted ones cannot be packed. Renames are not supported
  local changed
  changed="$(git status --porcelain --untracked-files=all | grep -v '^ \?D' | cut -c4- | sort)"
  if [[ -z "$changed" ]]; then
    echo "Изменённых и новых файлов нет: упаковывать нечего" >&2
    exit 1
  fi

  lists_dir="$(mktemp -d)"
  trap 'rm -rf "$lists_dir"' EXIT

  local errors=0 file owners owner_count participant path
  while IFS= read -r file; do
    if is_ignored "$file"; then continue; fi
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
  done <<< "$changed"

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
  echo "Порядок пушей любой: архивы не пересекаются и не зависят друг от друга."
  echo "Шаги для каждого: docs/contributions.md"
}

main "$@"
