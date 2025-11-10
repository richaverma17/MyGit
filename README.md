# Mini Version Control System


## Compilation Instructions


```bash
   g++ -o mygit main.cpp -lssl -lcrypto -lz -std=c++17
```

### To Create repository
   - ./mygit init

### Hash Object

   - ./mygit hash-object [-w] <file_name>

### Cat File
  - ./mygit cat-file <_flag> <file_sha>

  ## Flags
      - -p
      - -t
      - -s
  
### Write Tree
  - ./mygit write-tree
  
### List Tree (ls-tree)
   - ./mygit ls-tree [--name-only] <tree_sha>
   
### Add Files
   - ./mygit add .
   - ./mygit add <file_1> <file_2>
   
### Commit Changes
   - ./mygit commit -m "Commit message"
   
### Log Command
   - ./mygit log
   
### Checkout Command
   - ./mygit checkout <commit_sha>
   

