import json
import os


def main():
    summary_file = os.environ.get("GITHUB_STEP_SUMMARY")
    json_path = "src/test_results.json"

    lines = [
        "### 🧪 PlatformIO Unit Test Results",
        "| Test Case | Status | Duration |",
        "| :--- | :---: | :---: |",
    ]

    if not os.path.exists(json_path):
        lines.append(
            f"| *File `{json_path}` not found (Build or Setup Error)* | ⚠️ ERROR | - |"
        )
    else:
        with open(json_path, "r", encoding="utf-8") as f:
            data = json.load(f)

        # PlatformIO nutzt je nach Version 'test_suites'/'test_cases' oder 'suites'/'cases'
        suites = data.get("test_suites") or data.get("suites") or []
        found_cases = 0

        for suite in suites:
            cases = suite.get("test_cases") or suite.get("cases") or []
            for case in cases:
                found_cases += 1
                name = case.get("name", "Unknown")
                status = case.get("status", "UNKNOWN")
                icon = "✅" if status == "PASSED" else "❌"
                duration = f"{case.get('duration', 0):.3f}s"
                lines.append(f"| `{name}` | {icon} {status} | {duration} |")

        if found_cases == 0:
            lines.append("| *No test cases parsed from JSON* | ⚠️ WARNING | - |")

    output = "\n".join(lines) + "\n"

    # Zusätzlich direkt ins Step-Log ausgeben zur Kontrolle
    print(output)

    if summary_file:
        with open(summary_file, "a", encoding="utf-8") as out:
            out.write(output)
    else:
        print("Warning: GITHUB_STEP_SUMMARY is not set.")


if __name__ == "__main__":
    main()
