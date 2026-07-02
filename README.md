# OS Archive

서울대학교 컴퓨터공학부 운영체제 과목 자료 아카이브입니다.

## Structure

- `course-materials/`: `/home/dennis0405/os`에서 정리한 강의 자료, OSTEP 기반 실습/정리 노트, 기말 정리 자료입니다.
- `assignment-docs/`: `/home/dennis0405/os-assignment`에 있던 PA별 README와 이미지 자료입니다.
- `xv6-branch-snapshots/`: `/home/dennis0405/xv6-riscv-snu`의 `pa1`부터 `pa4`까지 로컬 브랜치를 각각 source snapshot으로 export한 자료입니다.

## Notes

- `.git`, `.venv`, `.cache`, `.agents`, `.codex`, `.claude`, `.vscode` 같은 작업 환경 디렉터리는 제외했습니다.
- OSTEP 실습 중 빌드로 생성된 실행파일과 xv6 빌드 산출물은 제외하고, 소스/스크립트/문서/input 파일 위주로 보존했습니다.
- xv6 snapshot은 branch commit의 tracked 파일에서 환경/빌드 산출물을 필터링한 source snapshot이며, branch commit 정보는 `xv6-branch-snapshots/MANIFEST.md`에 기록했습니다.
