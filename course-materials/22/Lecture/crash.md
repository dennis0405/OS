### File System Consistency {toggle="true"}
	#### Crash consistency 문제 {toggle="true"}
		- 하나의 system call(`creat()`, `write()`, `unlink()`, `rename()` 등)을 처리하려면 여러 disk write가 필요할 수 있음.
		- 디스크는 보통 **single sector write atomicity** 정도만 보장.
		- 여러 metadata/data write 중간에 power loss, kernel panic, hardware fault가 발생하면 on-disk structure가 일부만 갱신될 수 있음.
		- 목표: FS를 한 consistent state에서 다음 consistent state로 **atomic하게** 이동시키는 것.

### Example: Appending Data {toggle="true"}
	#### Initial state {toggle="true"}
		- 파일은 기존 data block `Da` 하나를 가리킴.
		- inode `I`, inode bitmap, data bitmap, data blocks가 서로 일관됨.
	#### Append 결과 {toggle="true"}
		- 새 data block `Db`를 추가하려면 최소 세 가지가 바뀜:
			- updated inode `I'`: size 증가, 새 block pointer 추가.
			- updated data bitmap `DB'`: `Db`가 in-use임을 표시.
			- data block `Db`: 실제 사용자 데이터.
		- 이 세 write가 모두 atomic하게 묶이지 않으면 crash scenario가 생김.

### Crash Scenarios: Safe Cases {toggle="true"}
	#### Everything touched media {toggle="true"}
		- `I'`, `DB'`, `Db`가 모두 디스크에 반영됨.
		- append가 완료된 consistent state.
	#### Nothing touched media {toggle="true"}
		- page cache나 disk write buffer에만 있었고 디스크에는 아무 것도 반영되지 않음.
		- append 이전 consistent state로 남음.
	#### Only data block is written {toggle="true"}
		- `Db`만 디스크에 쓰임.
		- inode가 `Db`를 가리키지 않고 data bitmap도 free로 표시하므로 FS metadata 관점에서는 append가 없었던 것과 같음.
		- 사용자 데이터는 잃을 수 있지만 metadata consistency 문제는 없음.

### Crash Scenarios: Inconsistent Cases {toggle="true"}
	#### Only updated inode is written {toggle="true"}
		- `I'`가 block 5(`Db`)를 가리키지만 data bitmap은 block 5가 free라고 말함.
		- read 시 old contents 또는 garbage를 읽을 수 있음.
		- 이후 block 5가 다른 파일에 할당되면 두 inode가 같은 block을 공유하는 심각한 오류 발생.
	#### Only updated data bitmap is written {toggle="true"}
		- data bitmap은 block 5가 allocated라고 하지만 어떤 inode도 block 5를 가리키지 않음.
		- block 5는 다시 사용되지 않는 **space leak / lost block** 이 됨.
	#### Inode + bitmap only {toggle="true"}
		- metadata는 일관됨: inode가 block 5를 가리키고 bitmap도 in-use로 표시.
		- 하지만 `Db`가 쓰이지 않았다면 read 시 garbage data를 얻을 수 있음.
		- FS metadata consistency와 user data correctness가 다를 수 있음을 보여줌.
	#### Inode + data only {toggle="true"}
		- inode와 data는 맞지만 bitmap은 free라고 표시.
		- 이후 같은 block이 재할당되어 double allocation 가능.
	#### Bitmap + data only {toggle="true"}
		- bitmap은 allocated라고 하지만 inode pointer가 없음.
		- lost block / space leak.

### FSCK {toggle="true"}
	#### File System Checker {toggle="true"}
		- UNIX의 check-and-repair tool. Windows의 Scandisk와 유사.
		- FS가 mount되어 사용되기 전에 실행됨.
		- crash 후 전체 FS를 scan하여 모순을 찾고 가능한 방식으로 고침.
	#### 검사 항목 {toggle="true"}
		- Inode bitmap consistency.
		- Data bitmap consistency.
		- Inode link count.
		- Duplicated 또는 invalid data block pointers.
		- Superblock, inode, directory integrity.

### FSCK: Fixing Examples {toggle="true"}
	#### Data bitmap inconsistency {toggle="true"}
		- inode pointer들을 scan해 실제로 참조되는 block 집합을 계산.
		- data bitmap이 이 집합과 다르면 bitmap을 고침.
	#### Duplicated data block pointers {toggle="true"}
		- 서로 다른 inode가 같은 data block을 가리키면 duplicate pointer.
		- 어느 쪽이 잘못인지 명확하지 않을 수 있음.
		- 가능한 경우 block copy를 만들거나, 의심되는 inode를 정리.
	#### Link count inconsistency {toggle="true"}
		- directory tree를 scan해 각 inode를 참조하는 directory entry 수를 다시 계산.
		- inode의 stored link count와 다르면 link count를 수정.
	#### Lost file {toggle="true"}
		- inode는 allocated인데 어떤 directory entry도 가리키지 않음.
		- 임시 이름을 만들어 `/lost+found` 아래로 연결할 수 있음.

### FSCK Problems {toggle="true"}
	#### 너무 느림 {toggle="true"}
		- 여러 phase로 전체 directory tree와 block pointer를 scan해야 함.
		- 슬라이드 예: 600GB disk fsck에 약 70분.
	#### 구현 복잡성 {toggle="true"}
		- FS 내부 구조를 매우 자세히 알아야 정확히 검사/수정 가능.
		- 고치는 방법이 항상 명확하지 않음.
	#### Correct state를 알 수 없음 {toggle="true"}
		- `fsck`는 "사용자가 의도한 상태"가 아니라 **metadata가 consistent한 상태**를 만들 뿐.
		- 예: inode와 bitmap은 맞지만 data block이 garbage인 경우, `fsck`만으로 사용자 데이터를 복구할 수 없음.

### Journaling {toggle="true"}
	#### Write-ahead logging {toggle="true"}
		- Database transaction에서 온 기법.
		- 최종 위치를 덮어쓰기 전에 변경 내용을 journal/log 영역에 먼저 기록.
		- journal이 안전하게 디스크에 기록된 뒤에만 최종 위치에 checkpoint.
	#### Crash recovery {toggle="true"}
		- Journal write가 commit되지 않았다면 journal을 discard.
		- Commit된 transaction이면 journal 내용을 기반으로 final on-disk locations에 redo.
		- 전체 disk scan 대신 journaling area만 scan하므로 recovery가 빠름.
	#### 사용 예 {toggle="true"}
		- Linux Ext3/4, ReiserFS, IBM JFS, SGI XFS, Windows NTFS 등.

### Example: Appending Data with Journal {toggle="true"}
	#### Step 1: Journal write {toggle="true"}
		- Journal에 transaction begin block `TxB`를 씀.
		- 변경될 block들의 새 내용도 journal에 씀:
			- updated inode block `IN'`.
			- updated data bitmap block `DB'`.
			- new data block `Db`.
	#### Step 2: Journal commit {toggle="true"}
		- Commit block `TxE`를 journal에 씀.
		- `TxE`까지 안전하게 기록되면 transaction은 committed 상태.
	#### Step 3: Checkpoint {toggle="true"}
		- `IN'`, `DB'`, `Db`를 실제 final on-disk locations에 씀.
		- checkpoint 중 crash가 나도 journal이 committed라면 recovery에서 redo 가능.

### Recovery {toggle="true"}
	#### Crash between step 1 and 2 {toggle="true"}
		- Journal write가 commit되지 않음.
		- Journal 내용을 버리고 append 이전 상태로 rollback.
	#### Crash between step 2 and 3 {toggle="true"}
		- 어떤 final block이 실제로 반영됐는지는 중요하지 않음.
		- Journal의 committed transaction을 replay해 final location을 overwrite.
		- 이 방식은 **redo logging / roll-forward recovery**.

### Optimizing Journaling {toggle="true"}
	#### Circular log {toggle="true"}
		- Journal 공간은 유한하므로 transaction이 checkpoint된 뒤 free로 표시하고 재사용.
	#### Batching log updates {toggle="true"}
		- 여러 update를 global transaction에 모아 한 번에 commit.
		- Ext3/4는 예를 들어 약 5초 단위로 batch 가능.
	#### Journal checksums {toggle="true"}
		- Journal contents checksum으로 partial journal write를 감지.
		- Journal write와 commit 사이의 write barrier 비용을 줄일 수 있음.
	#### Metadata journaling {toggle="true"}
		- 사용자 data는 journal에 쓰지 않고 metadata만 journal.
		- Metadata consistency만 보장하므로 data가 garbage를 가리키지 않도록 추가 ordering이 필요.
		- Ext3/4의 ordered journaling은 data write를 journal commit보다 먼저 강제.

### Summary {toggle="true"}
	#### 핵심 비교 {toggle="true"}
		- `fsck`: inconsistency를 허용하고 reboot 시 전체 FS scan으로 고침. 단순하지만 느림.
		- Journaling: 변경 내용을 먼저 log에 남겨 crash recovery를 log scan과 redo로 제한. 정상 경로 write overhead를 대가로 recovery를 빠르게 함.
	#### 기억할 점 {toggle="true"}
		- Metadata consistency와 user data correctness는 다름.
		- Commit block이 recovery의 기준점.
		- Ordered metadata journaling은 "pointed-to data before pointer metadata" 원칙을 사용.
