Project 4 Compilation and execution instructions:

1. To compile => simply run "make" which will produce an executable "defrag".

2. To run the executable use:
    "./defrag images_frag/disk_frag_X" (Replace X with any of the 3 images in the images_frag directory).
    You should receive a message "defragmentation completed to file => disk_defrag".

3. Comparing the defragmented file(disk_defrag) with its images_defrag counterpart using the 
   "python3 diff_scripts/diff.py disk_defrag images_defrag/disk_defrag_X " command.

4. You can use "make clean" to delete the executable "defrag" and defragmented file(disk_defrag).
