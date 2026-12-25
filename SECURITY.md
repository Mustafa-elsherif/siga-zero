# Security

Please report a vulnerability privately through **Security → Report a vulnerability** on GitHub, not in a public issue. You will get an answer within a week.

What the project does to stay safe:

- The page is static. The engine runs in a worker in your browser, nothing is sent anywhere, and a content security policy allows only the page's own files.
- A game that is kept for later stays in the browser's own storage, and is checked move by move before it is taken up again.
- The engine is C++. Its rules and tables are tested with every step in memory watched, and the file that the page has is compared, byte for byte, with one built from this source on each push.
- Networks and tables are plain numbers. Nothing that is loaded can run.
- Every GitHub Action is pinned by commit, and the packages by hash. CodeQL and checks for known holes run on each push and every week. Workflows can only read.
