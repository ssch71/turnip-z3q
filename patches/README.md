# patches/

여기에 `*.patch` 넣으면 빌드 전에 Mesa 소스에 순서대로 `git apply --3way` 됩니다.
파일명 앞에 0001-, 0002- 붙여서 순서 관리하세요.

만드는 법:
    cd mesa && (수정) && git diff > ../patches/0001-my-change.patch
