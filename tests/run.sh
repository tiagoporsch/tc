#!/usr/bin/env bash

if (( $# != 2 )); then
  echo "usage: $0 <tc> <file>" >&2
  exit 2
fi

temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT

passed=0
failed=0

awk -v dir="$temp" '/^\/\/ case: /{ n++ } n > 0 { print > (dir "/case" n ".t") }' "$2"
for file in $(ls "$temp"/case*.t | sort -V); do
  case=$(sed -n 's|^// case: ||p' "$file")
  expected_exit=$(sed -n 's|^// exit: \{0,1\}||p' "$file")
  expected_error=$(sed -n 's|^// error: \{0,1\}||p' "$file")
  expected_output=$(sed -n 's|^// output: \{0,1\}||p' "$file" | awk '{ gsub(/\\n/, "\n"); printf "%s", $0 }')

  error=$("$1" "$file" "-o" "$temp/program" 2>&1)

  if [[ -n "$expected_error" ]]; then
    if [[ -z "$error" ]]; then
      echo "FAIL $case: compiled, but expected error '$expected_error'"
      failed=$((failed + 1))
    elif [[ "$error" != *"$expected_error"* ]]; then
      echo "FAIL $case: expected error '$expected_error', got: $error"
      failed=$((failed + 1))
    else
      passed=$((passed + 1))
    fi
  else
    if [[ -n "$error" ]]; then
      echo "FAIL $case: compile error: $error"
      failed=$((failed + 1))
    else
      output=$("$temp/program")
      exit=$?
      if [[ "$exit" != "${expected_exit:-0}" ]]; then
        echo "FAIL $case: expected exit ${expected_exit:-0}, got $exit"
        failed=$((failed + 1))
      elif [[ "${output}" != "${expected_output}" ]]; then
        echo "FAIL $case: expected output '$expected_output', got '${output//$'\n'/$'\\n'}'"
        failed=$((failed + 1))
      else
        passed=$((passed + 1))
      fi
    fi
  fi
done

echo "$passed passed, $failed failed"
[ "$failed" -eq 0 ]
