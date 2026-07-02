### OSTEP Chapter 39 — Interlude: Files and Directories {toggle="true"}
	#### 도입: 영속성 (persistent storage) {toggle="true"}
		- 지금까지는 CPU 가상화(process)와 메모리 가상화(address space)를 다뤘음.
		- 이제 추가되는 퍼즐 조각이 **persistent storage** — HDD/SSD처럼 전원이 꺼져도 데이터가 남는 장치.
		- 메모리와 달리 사용자가 *진짜로 신경 쓰는* 데이터가 살므로 OS는 더 조심해야 함.
		- **CRUX**: OS는 persistent device를 어떻게 관리해야 하는가? API와 구현의 핵심 측면은?

### 39.1 Files And Directories {toggle="true"}
	#### File {toggle="true"}
		- byte의 1차원 배열, 읽고 쓸 수 있음.
		- 각 파일에 **low-level name** (보통 숫자)가 있고 이를 **inode number (i-number)** 라고 부름.
		- 대부분의 OS는 파일 내용이 무엇인지(텍스트/이미지/코드) 모른다 — 단지 안전하게 보관해 줄 뿐.
	#### Directory {toggle="true"}
		- 파일처럼 자기 i-number를 가지지만 내용은 **(user-readable name, low-level name) 쌍의 리스트**.
		- 예: 파일 "foo"의 inode가 10이면, foo가 속한 directory에 `("foo", 10)` entry가 있음.
		- 각 entry는 파일 또는 또 다른 directory를 가리킴 → 임의의 **directory tree**.
	#### Pathname {toggle="true"}
		- UNIX root는 `/`, separator도 `/`.
		- 예: `/foo/bar.txt`는 root → foo → bar.txt에 대한 **absolute pathname**.
		- 서로 다른 디렉터리에 있다면 같은 이름의 파일이 존재 가능.
	#### TIP: think carefully about naming {toggle="true"}
		- UNIX에서는 파일·디바이스·파이프·프로세스(`/proc`) 등 거의 모든 것이 FS 이름공간으로 통합됨 — 이 균일성이 시스템을 단순·모듈화함.
		- 확장자(`.c`, `.jpg`, …)는 보통 **관례**일 뿐, 강제되지 않음.

### 39.2 The File System Interface {toggle="true"}
	#### 챕터 로드맵 {toggle="true"}
		- 파일을 만들고, 접근하고, 지우는 기본 인터페이스를 다룸.
		- 끝에 가서는 "왜 delete가 아니라 `unlink()`인가?" 라는 미스터리를 풀게 됨.

### 39.3 Creating Files {toggle="true"}
	#### `open()` with `O_CREAT` {toggle="true"}
		- ```
		  int fd = open("foo", O_CREAT|O_WRONLY|O_TRUNC, S_IRUSR|S_IWUSR);
		  ```
		- `O_CREAT`: 없으면 새로 만들고, `O_WRONLY`: write 전용, `O_TRUNC`: 있으면 size 0으로 잘라냄.
		- 세 번째 인자는 permission (owner 읽기·쓰기).
	#### ASIDE — `creat()` 시스템 콜 {toggle="true"}
		- 옛날에는 `int fd = creat("foo");` 사용 (= `O_CREAT|O_WRONLY|O_TRUNC`).
		- `open()`이 모두 흡수해서 거의 사용 안 함.
		- Ken Thompson 曰: "다시 만든다면 `creat`을 `create`로 철자할 것."
	#### File descriptor {toggle="true"}
		- `open()`의 리턴값은 **integer fd** — 프로세스 내 private.
		- read·write 등은 fd로 파일을 가리킴 → fd는 일종의 **capability** (불투명 핸들).
		- xv6 기준:
			- ```
			  struct proc {
			      ...
			      struct file *ofile[NOFILE];  // open files
			      ...
			  };
			  ```
		- fd로 indexing되는 배열이 각 process마다 존재.

### 39.4 Reading And Writing Files {toggle="true"}
	#### `cat foo` 의 strace 예 {toggle="true"}
		- ```
		  open("foo", O_RDONLY|O_LARGEFILE) = 3
		  read(3, "hello\n", 4096)          = 6
		  write(1, "hello\n", 6)            = 6
		  read(3, "", 4096)                 = 0
		  close(3)                          = 0
		  ```
		- 첫 `open()`이 fd 3을 반환하는 이유: **0=stdin, 1=stdout, 2=stderr** 가 이미 열려 있음.
	#### TIP: `strace` (and friends) {toggle="true"}
		- 프로그램이 어떤 시스템 콜을 하는지 추적하는 도구. `dtruss`(Mac), `truss`(구 UNIX)도 비슷.
		- `-f` (fork 추적), `-t` (시각), `-e trace=open,close,read,write` (특정 콜만).
	#### read/write 의미 {toggle="true"}
		- `read(fd, buf, count)`: 어떤 파일에서 읽을지는 fd로 알아내고 buf에 채움. 반환값은 실제 읽은 바이트 수 (EOF면 0).
		- write도 비슷한 패턴, 보통 `close()`로 마침.

### ASIDE — Open File Table {toggle="true"}
	#### 자료 구조 {toggle="true"}
		- 각 프로세스는 fd 배열을 가짐. 각 fd는 **system-wide open file table**의 entry를 가리킴.
		- entry는 어떤 underlying file을 가리키는지, **current offset**, 가독성/가쓰기성 등을 기록.

### 39.5 Reading And Writing, But Not Sequentially — `lseek()` {toggle="true"}
	#### 함수 시그니처 {toggle="true"}
		- ```
		  off_t lseek(int fildes, off_t offset, int whence);
		  ```
		- whence:
			- `SEEK_SET`: offset = `offset`.
			- `SEEK_CUR`: offset = current + `offset`.
			- `SEEK_END`: offset = file size + `offset`.
	#### Current offset 갱신 {toggle="true"}
		- read/write는 **암묵적으로** offset에 N을 더함.
		- `lseek()`는 **명시적으로** offset을 바꿈 (디스크 I/O는 일으키지 않음).
	#### xv6 `struct file` (단순화) {toggle="true"}
		- ```
		  struct file {
		      int ref;
		      char readable;
		      char writable;
		      struct inode *ip;
		      uint off;
		  };
		  ```
		- 전체 open file table은 `struct { spinlock lock; struct file file[NFILE]; } ftable;`.
	#### ASIDE — `lseek()` ≠ disk seek {toggle="true"}
		- `lseek()`은 단지 OS 메모리의 변수를 바꿀 뿐, **디스크 헤드 움직임을 직접 일으키지 않음**.
		- 다만 random offset에 read/write가 일어나면 그 결과로 disk seek이 발생할 수는 있음.
	#### 예제 1 — 순차 read of 300B file (100B씩) {toggle="true"}
		- ```
		  fd = open("file", O_RDONLY);   ret=3, offset=0
		  read(fd, buf, 100);            ret=100, offset=100
		  read(fd, buf, 100);            ret=100, offset=200
		  read(fd, buf, 100);            ret=100, offset=300
		  read(fd, buf, 100);            ret=0,   offset=300   ← EOF
		  close(fd);
		  ```
	#### 예제 2 — 같은 파일을 두 번 open {toggle="true"}
		- 서로 다른 fd(3, 4)는 OFT의 다른 entry(10, 11)를 가리킴 → 각자의 offset이 독립적으로 갱신.
	#### 예제 3 — `lseek` 후 read {toggle="true"}
		- ```
		  fd = open("file", O_RDONLY);          ret=3,   offset=0
		  lseek(fd, 200, SEEK_SET);             ret=200, offset=200
		  read(fd, buf, 50);                    ret=50,  offset=250
		  close(fd);
		  ```

### 39.6 Shared File Table Entries — `fork()` and `dup()` {toggle="true"}
	#### 일반 케이스 {toggle="true"}
		- 보통은 fd 하나가 OFT entry 하나에 1:1 매핑. 두 프로세스가 같은 파일을 따로 열면 각자 자기 entry를 가짐.
	#### `fork()`로 인한 공유 {toggle="true"}
		- 자식이 부모의 fd 테이블을 복제하면, **두 프로세스가 같은 OFT entry를 공유**.
		- 그래서 entry에는 **reference count**가 있고, 둘 다 close해야 entry 해제.
		- 예 (`fork-seek.c`): 자식이 `lseek(fd, 10, SEEK_SET)` 후 종료, 부모가 wait 후 offset 확인 → 부모도 10을 봄.
		- 응용: 협력하는 자식들이 같은 출력 파일에 추가 coordination 없이 쓸 수 있음.
	#### `dup()` / `dup2()` / `dup3()` {toggle="true"}
		- 한 프로세스 내에서 fd 두 개가 같은 OFT entry를 가리키게 만듦.
		- shell의 **output redirection** 구현 시 핵심 도구.
		- 예:
			- ```
			  int fd  = open("README", O_RDONLY);
			  int fd2 = dup(fd);
			  // fd와 fd2는 상호 교환 가능
			  ```

### 39.7 Writing Immediately — `fsync()` {toggle="true"}
	#### Write buffering {toggle="true"}
		- `write()`는 보통 "나중에" 디스크에 쓰겠다는 약속일 뿐 — FS가 메모리에 5~30초 정도 모아둠.
		- 응용 관점에서는 빠른 반면, crash 시 손실 가능.
	#### `fsync(int fd)` {toggle="true"}
		- 해당 fd가 가리키는 파일의 **dirty data를 모두 강제로 디스크에 내림**.
		- DBMS의 recovery protocol에선 필수.
		- 사용 예:
			- ```
			  int fd = open("foo", O_CREAT|O_WRONLY|O_TRUNC, S_IRUSR|S_IWUSR);
			  write(fd, buffer, size);
			  fsync(fd);
			  ```
	#### 함정 — 부모 directory도 fsync 필요 {toggle="true"}
		- 새 파일을 만들 때는 `foo`뿐 아니라 **`foo`를 담은 directory도 fsync** 해야 디렉터리 entry가 영속적으로 안정됨.
		- 응용 레벨에서 자주 빠뜨리는 버그 (Pillai et al. 2013, 2014).

### 39.8 Renaming Files — `rename()` {toggle="true"}
	#### `mv foo bar`의 시스템 콜 {toggle="true"}
		- `rename(char *old, char *new)` — 두 인자만 받음.
	#### Atomic rename {toggle="true"}
		- 보통 **system crash에 대해 atomic** — crash 시 결과는 "old name" 또는 "new name" 둘 중 하나.
		- 중간 상태가 없으므로 **atomic file update** 구현에 핵심.
	#### Editor의 atomic update pattern {toggle="true"}
		- ```
		  int fd = open("foo.txt.tmp", O_WRONLY|O_CREAT|O_TRUNC, S_IRUSR|S_IWUSR);
		  write(fd, buffer, size);
		  fsync(fd);
		  close(fd);
		  rename("foo.txt.tmp", "foo.txt");
		  ```
		- 임시 파일에 새 버전을 모두 쓰고 fsync 후 rename → 원자적으로 swap.

### ASIDE — `mmap()` and Persistent Memory (guest aside, T. Kelly) {toggle="true"}
	#### `mmap()` 개념 {toggle="true"}
		- 파일의 byte offset과 프로세스의 virtual address 사이에 대응을 만드는 시스템 콜.
		- 파일을 backing file, 매핑된 메모리를 in-memory image라 부름.
		- load/store 인스트럭션으로 파일 내용에 접근 가능 → **persistent memory** 추상화.
	#### `pstack` 예 {toggle="true"}
		- ps.img를 mmap해 `p->n` (스택 크기), `p->stack[]` (배열) 로 사용 → push/pop이 후속 실행에도 유지.
		- crash로 인한 inconsistency 위험은 따로 **atomic update 메커니즘**으로 막아야 함.

### 39.9 Getting Information About Files — `stat()` {toggle="true"}
	#### `stat()` / `fstat()` {toggle="true"}
		- 파일에 대한 메타데이터(metadata)를 `struct stat`에 채움:
			- ```
			  struct stat {
			      dev_t     st_dev;     // 디바이스 ID
			      ino_t     st_ino;     // inode 번호
			      mode_t    st_mode;    // 권한
			      nlink_t   st_nlink;   // hard link 수
			      uid_t     st_uid;     // owner UID
			      gid_t     st_gid;     // owner GID
			      dev_t     st_rdev;    // 특수 파일이면 디바이스 ID
			      off_t     st_size;    // 바이트 단위 크기
			      blksize_t st_blksize; // FS I/O block size
			      blkcnt_t  st_blocks;  // 할당된 block 수
			      time_t    st_atime, st_mtime, st_ctime;
			  };
			  ```
	#### 커맨드라인 `stat` {toggle="true"}
		- ```
		  $ stat file
		  File: 'file'
		  Size: 6  Blocks: 8  IO Block: 4096  regular file
		  Device: 811h/2065d  Inode: 67158084  Links: 1
		  Access: (0640/-rw-r-----)  Uid: 30686  Gid: 30686
		  Access/Modify/Change: 2011-05-03 15:50:20
		  ```
		- FS는 이런 정보를 **inode**라는 구조체로 디스크에 영속 저장, 활성 inode는 메모리 캐시.

### 39.10 Removing Files — `unlink()` {toggle="true"}
	#### `rm foo`의 strace {toggle="true"}
		- ```
		  unlink("foo") = 0
		  ```
		- 왜 `delete`나 `remove`가 아니라 `unlink`인가? → §39.14에서 풀림.

### 39.11 Making Directories — `mkdir()` {toggle="true"}
	#### Directory는 직접 write 불가 {toggle="true"}
		- Directory format은 FS metadata로 간주됨 — 사용자가 직접 쓰면 무결성이 깨질 수 있음.
		- 디렉터리 변경은 `creat`/`mkdir`/`unlink` 등 **간접적** 방법만 허용.
	#### `mkdir("foo", 0777)` {toggle="true"}
		- 새 directory는 "empty"지만 사실 두 entry는 들어 있음:
			- `.` — 자기 자신.
			- `..` — 부모 directory.
		- `ls -a`로 보면 `./`, `../`가 늘 보임.

### 39.12 Reading Directories — `opendir`/`readdir`/`closedir` {toggle="true"}
	#### 예제 (간단한 ls) {toggle="true"}
		- ```
		  DIR *dp = opendir(".");
		  struct dirent *d;
		  while ((d = readdir(dp)) != NULL) {
		      printf("%lu %s\n", (unsigned long) d->d_ino, d->d_name);
		  }
		  closedir(dp);
		  ```
	#### `struct dirent` {toggle="true"}
		- ```
		  struct dirent {
		      char           d_name[256]; // 파일명
		      ino_t          d_ino;       // inode 번호
		      off_t          d_off;       // 다음 dirent 까지의 offset
		      unsigned short d_reclen;    // 이 record 의 길이
		      unsigned char  d_type;      // 파일 종류
		  };
		  ```
		- 디렉터리 entry 자체는 정보가 빈약하므로 `ls -l` 같은 도구는 entry마다 `stat()`을 추가로 호출.

### 39.13 Deleting Directories — `rmdir()` {toggle="true"}
	#### 제약 {toggle="true"}
		- 파일 삭제와 달리 디렉터리 삭제는 위험 — 큰 데이터가 한 번에 날아갈 수 있음.
		- `rmdir()`는 디렉터리가 **empty (=., ..만 존재)**일 때만 성공.

### 39.14 Hard Links — `link()` {toggle="true"}
	#### `link(old, new)` {toggle="true"}
		- 같은 inode 번호를 가리키는 **새 이름**을 directory에 추가 — 파일 복사 X.
		- `ls -i file file2` → 둘이 동일한 i-number를 보임.
	#### "unlink"라는 이름의 정체 {toggle="true"}
		- 파일 생성은 사실 두 가지를 한 것:
			- (1) inode를 만들어 metadata를 추적.
			- (2) 그 inode에 human-readable name을 **link**하여 directory에 넣음.
		- 따라서 삭제는 directory에서 그 link를 떼는 것 → `unlink()` 가 자연스러운 이름.
	#### Reference (link) count {toggle="true"}
		- inode에 link count 보관 — `unlink`마다 감소.
		- 0이 되면 **그때서야** inode와 data block이 진짜 해제.
		- 예시:
			- `echo hello > file` → Links: 1.
			- `ln file file2` → Links: 2.
			- `ln file2 file3` → Links: 3.
			- `rm file` → Links: 2; `rm file2` → 1; `rm file3` → 0 (실제 삭제).

### 39.15 Symbolic Links {toggle="true"}
	#### 동기 — hard link의 한계 {toggle="true"}
		- 디렉터리에는 hard link 금지 (사이클 위험).
		- FS 경계를 넘는 hard link 금지 (inode 번호는 FS 내에서만 unique).
		- 그래서 도입된 **symbolic (soft) link** [MJLF84].
	#### `ln -s old new` {toggle="true"}
		- symlink는 **별도의 파일 타입** — 자기 inode를 가지며 데이터로 **대상 pathname 문자열**을 보관.
		- `ls -al`에서 `l`로 표시, 크기는 가리키는 문자열의 길이 (e.g. `file`이면 4B).
	#### Dangling reference {toggle="true"}
		- 가리키던 파일을 지우면 symlink는 살아 있지만 `cat`은 "No such file or directory" 실패.
		- 반면 hard link는 마지막 unlink 시까지 inode가 살아 있음.

### 39.16 Permission Bits And Access Control Lists {toggle="true"}
	#### 9-bit permission {toggle="true"}
		- `ls -l` 의 `-rw-r--r--` 등: 첫 글자는 type (`-` 일반, `d` 디렉터리, `l` symlink), 나머지 9비트가 권한.
		- 세 그룹 × 3비트 = **owner / group / other** 각각 read·write·execute.
		- `chmod 600 foo.txt` → `rw-------` (owner만 읽기·쓰기).
	#### execute bit의 의미 {toggle="true"}
		- 일반 파일에는 "실행 가능 여부".
		- **디렉터리에는 `cd` 가능 여부** + (write bit와 함께) 그 안에 파일 만들 수 있는지를 결정.
	#### Access Control List (ACL) {toggle="true"}
		- 권한 비트의 owner/group/other 모델은 표현력이 부족.
		- AFS 등 분산 FS는 디렉터리마다 **ACL**을 둠 (lookup/insert/delete/admin/read/write/lock 등).
		- 예: `fs listacl private` → `remzi rlidwka`, `fs setacl private/ andrea rl`.
	#### ASIDE — Superuser {toggle="true"}
		- 로컬 FS의 **root**, AFS의 `system:administrators` 그룹 등 권한 비트를 무시할 수 있는 user.
		- 강력하지만 보안상 명백한 위험 (계정 탈취 시 모든 데이터가 위협).

### 39.17 Making And Mounting A File System {toggle="true"}
	#### `mkfs` {toggle="true"}
		- 빈 디스크 파티션(예: `/dev/sda1`)에 특정 FS 타입(ext3 등)으로 **빈 FS** (root directory만 있는)를 만들어 줌.
	#### `mount` {toggle="true"}
		- 시스템 콜 `mount()`를 부르는 프로그램.
		- "mount point"인 기존 directory에 새 FS를 붙여 트리를 확장.
		- 예: `mount -t ext3 /dev/sda1 /home/users` → 이후 `/home/users/...` 가 그 FS의 root.
	#### `mount` 출력 예 {toggle="true"}
		- ```
		  /dev/sda1 on /            type ext3  (rw)
		  proc      on /proc        type proc  (rw)
		  sysfs     on /sys         type sysfs (rw)
		  /dev/sda5 on /tmp         type ext3  (rw)
		  tmpfs     on /dev/shm     type tmpfs (rw)
		  AFS       on /afs         type afs   (rw)
		  ```
		- 디스크 FS, `/proc` (process info), `tmpfs` (임시), AFS (분산) 등 다양한 FS가 하나의 트리로 통합.
	#### TIP — TOCTTOU (Time Of Check To Time Of Use) {toggle="true"}
		- 1974 McPhee가 지적한 race condition: validity check와 실제 사용 사이에 다른 task가 상태를 바꿔치기.
		- 예: mail 서버(root)가 `lstat()`로 inbox가 정상 파일임을 확인한 뒤 append → 그 사이 사용자가 inbox를 `rename`해 `/etc/passwd`로 가리키게 함 → 서버가 `/etc/passwd`를 덮어써 root 계정 추가 가능.
		- 완전한 해법은 없음 (root 권한 service 줄이기, `O_NOFOLLOW`, transactional FS 등).
		- 결론: **권한 있는 코드는 정말 조심해서 작성**.

### 39.18 Summary {toggle="true"}
	#### 핵심 메시지 {toggle="true"}
		- UNIX의 FS 인터페이스는 겉보기엔 단순하지만 깊이가 있음 — 직접 많이 써 봐야 늘음.
		- 더 깊이 가려면 Stevens & Rago, *Advanced Programming in the UNIX Environment* (APUE) 참고.

### ASIDE — Key File System Terms {toggle="true"}
	#### 용어 정리 {toggle="true"}
		- **file**: byte 배열, unique한 low-level name (i-number) 을 가짐.
		- **directory**: (human-readable name, low-level name) tuple의 모음. 자기 자신도 i-number를 가지며 항상 `.`, `..` entry가 있음.
		- **directory tree / hierarchy**: root에서 시작하는 큰 트리.
		- **file descriptor**: `open()`이 반환하는 per-process 핸들, OFT entry를 가리킴.
		- **open file table** entry: 어느 파일을 가리키는지, **current offset**, 모드 등.
		- `read`/`write`는 offset을 자동 갱신, `lseek`은 명시적 random access.
		- 영속화는 `fsync()` 류로 강제 — 효율과 정확성 동시 만족이 어렵다.
		- 다중 이름은 **hard link** (같은 inode 공유) 또는 **symbolic link** (pathname 문자열) — 삭제는 결국 마지막 `unlink()`.
		- 공유 제어는 **permission bits** (기본) → **ACL** (더 정교).

### 참고 문헌 (선별) {toggle="true"}
	#### 인용 논문 {toggle="true"}
		- [BD96] Bishop & Dilger — TOCTTOU.
		- [CK+08] xv6 OS.
		- [H+18] TxFS — transactional FS.
		- [K19], [K20] Terence Kelly — persistent memory.
		- [K84] Killian — `/proc`.
		- [L84] Levy — Capability-based systems.
		- [MJLF84] McKusick et al. — FFS, symbolic links 도입.
		- [P+13], [P+14] Pillai et al. — application-level crash consistency.
		- [SK09] Saltzer & Kaashoek — Principles of Computer System Design.
		- [SR05] Stevens & Rago — APUE.
		- [T+08] Tsafrir et al. — Portable TOCTTOU 해결.
