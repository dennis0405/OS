# 19강 HW - Files and Directories

출처: OSTEP Chapter 39, *Interlude: Files and Directories* 하단 Homework.

이 과제는 `stat()`, `opendir()`, `readdir()`, `lseek()`, `open()`, `read()`, `close()` 같은 UNIX file API로 작은 command-line tool을 직접 구현해 보는 code 과제이다. 별도의 starter file은 없고, 각 문제에서 요구하는 프로그램을 직접 작성하면 된다.

## 파일

- `README.md`: 과제 위치와 메모
- `QUESTIONS.ko.md`: 문제 요약과 정답/해설

## 실행 예시

```bash
cd 19/HW
gcc -Wall -Wextra -o mystat mystat.c
./mystat .

gcc -Wall -Wextra -o myls myls.c
./myls -l .

gcc -Wall -Wextra -o mytail mytail.c
./mytail -10 somefile.txt

gcc -Wall -Wextra -o myfind myfind.c
./myfind .
```

## 문제 1

`stat`과 비슷한 프로그램을 작성하라. 파일 또는 디렉터리의 size, allocated blocks, reference/link count 등을 출력하고, 디렉터리 안에 파일과 하위 디렉터리를 만들고 지우면서 link count가 어떻게 변하는지 관찰하라.

<details>
<summary>정답/해설</summary>

핵심은 `stat(path, &st)`를 호출해 `struct stat`의 필드를 해석하는 것이다.

- `st_size`: 파일 크기. 일반 파일은 byte 단위 크기이고, 디렉터리는 디렉터리 엔트리를 담기 위한 내부 크기이다.
- `st_blocks`: 실제 할당된 block 수. sparse file이면 `st_size`에 비해 작을 수 있다.
- `st_nlink`: inode를 참조하는 directory entry 수이다.
- `st_mode`: file type과 permission bit를 함께 담고 있으므로 `S_ISREG`, `S_ISDIR` 같은 macro로 타입을 구분한다.

디렉터리의 link count는 보통 `2 + immediate subdirectory count`로 이해하면 된다. 자기 자신을 가리키는 `.`, 부모 디렉터리에서 자신을 가리키는 entry, 그리고 각 하위 디렉터리의 `..` entry가 link count에 반영된다. 일반 파일을 추가해도 부모 디렉터리의 link count는 증가하지 않지만, 하위 디렉터리를 추가하면 증가한다.

</details>

## 문제 2

`ls`와 비슷한 `myls`를 작성하라. 기본값은 현재 디렉터리를 listing하고, directory argument와 `-l` long-format option을 지원하라.

<details>
<summary>정답/해설</summary>

기본 구조는 `opendir()`로 디렉터리를 열고 `readdir()`로 entry를 순회하는 것이다. 인자가 없으면 `"."` 또는 `getcwd()`를 사용하고, 인자가 있으면 해당 경로를 대상으로 삼는다.

`-l`을 지원하려면 각 entry 이름만 출력하지 말고, directory path와 entry name을 합쳐 전체 경로를 만든 뒤 `stat()` 또는 `lstat()`을 호출한다. 그 결과에서 permission, type, link count, owner/group, size, modification time 등을 출력하면 된다. portable하게 만들려면 `dirent.d_type`에 의존하지 말고 `stat()` 결과로 file type을 판단하는 편이 안전하다.

</details>

## 문제 3

`tail`과 비슷한 `mytail`을 작성하라. 특히 큰 파일에서도 효율적으로 마지막 `n`줄만 출력하도록, 파일 끝 근처로 seek한 뒤 뒤에서부터 newline을 세어라.

<details>
<summary>정답/해설</summary>

파일 전체를 메모리에 올리는 구현은 큰 파일에서 비효율적이다. 더 좋은 구조는 다음과 같다.

1. `open()`으로 파일을 연다.
2. `lseek(fd, 0, SEEK_END)`로 파일 끝 offset을 구한다.
3. 4KB 또는 8KB 단위 buffer를 잡고, 끝에서 앞으로 이동하며 `read()`한다.
4. 읽은 buffer를 뒤에서 앞으로 훑으면서 `\n` 개수를 센다.
5. 원하는 줄 수만큼 newline을 찾으면 그 다음 byte부터 EOF까지 출력한다.

trailing newline이 없는 파일, 전체 줄 수가 `n`보다 작은 파일, 빈 파일도 edge case로 처리해야 한다. 출력 단계는 계산된 시작 offset으로 `lseek()`한 뒤 순방향으로 읽어 `write(STDOUT_FILENO, ...)`하면 된다.

</details>

## 문제 4

`find`와 비슷한 recursive search 프로그램을 작성하라. 현재 디렉터리 또는 argument로 받은 root에서 시작해 모든 file과 directory 이름을 재귀적으로 출력하고, 가능하면 조건 filtering을 추가하라.

<details>
<summary>정답/해설</summary>

DFS 형태로 구현하면 된다. 각 디렉터리에 대해 `opendir()`/`readdir()`를 사용하고, entry가 `"."` 또는 `".."`이면 건너뛴다. 그 외 entry는 전체 경로를 만들어 출력하고, `lstat()` 결과가 directory이면 재귀 호출한다.

symbolic link를 따라가면 cycle이 생길 수 있으므로 기본 구현은 `lstat()`을 사용해 symlink 자체를 보고, directory symlink는 재귀하지 않는 편이 안전하다. 추가 option으로는 name substring match, file type filtering, maximum depth, size filtering 등을 붙일 수 있다.

</details>
