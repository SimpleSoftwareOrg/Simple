# `blockpage/head`: the line at the top of a page

A pure helper package for `lib/view/blockpage`. It writes the parts of the head: the title, the button that loads the page again with its
time (`dated`), and the way back above the title. The words of the title and of the time come with the data of the page; the words of the
way back stand in the part, cut at `title_bytes`, because a screen reader hears them with "Back to " before them.
