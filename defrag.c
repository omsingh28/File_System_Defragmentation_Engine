#include<stdio.h>
#include<stdlib.h>
#include<string.h>
#define N_DBLOCKS 10 
#define N_IBLOCKS 4
struct superblock 
{
    int blocksize; /* size of blocks in bytes */
    int inode_offset; /* offset of inode region in blocks */
    int data_offset; /* data region offset in blocks */
    int swap_offset; /* swap region offset in blocks */
    int free_inode; /* head of free inode list */
    int free_block; /* head of free block list */
};
struct inode 
{  
    int next_inode; /* list for free inodes */  
    int protect;        /*  protection field */ 
    int nlink;  /* Number of links to this file */ 
    int size;  /* Number of bytes in file */   
    int uid;   /* Owner's user ID */  
    int gid;   /* Owner's group ID */  
    int ctime;  /* Time field */  
    int mtime;  /* Time field */  
    int atime;  /* Time field */  
    int dblocks[N_DBLOCKS];   /* Pointers to data blocks */  
    int iblocks[N_IBLOCKS];   /* Pointers to indirect blocks */  
    int i2block;     /* Pointer to doubly indirect block */  
    int i3block;     /* Pointer to triply indirect block */  
};
int LE_read(unsigned char *p)
{
    return(p[0]|p[1]<<8|p[2]<<16|p[3]<<24);
}/* Reading little endian notation into int */
void LE_write(unsigned char *p,int a)
{
    p[0] = a & 0xFF;
    p[1] = (a>>8) & 0xFF;
    p[2] = (a>>16) & 0xFF;
    p[3] = (a>>24) & 0xFF;
}/* Writing int into little endian format */
int blockcopy(unsigned char *frag,unsigned char *defrag,int ob,int ib,int *nfree,int d_region,int blocksize)
{
    if (ob==-1){
        return -1;
    }
    int nb = *nfree;
    *nfree = *nfree+1;
    unsigned char *source = frag + d_region + blocksize * ob;
    unsigned char *destin = defrag + d_region + blocksize * nb;
    memcpy(destin,source,blocksize);
    if (ib==0){
        return nb;
    }
    for(int offset = 0; offset<blocksize;offset+=4)
    {
        int oc = LE_read(source + offset);
        if (oc == -1)
        {
            LE_write(destin+offset,-1);
            break;
        }
        int nc = blockcopy(frag,defrag,oc,ib-1,nfree,d_region,blocksize);
        LE_write(destin+offset,nc);
    }
    return nb;
}/* Recursive calls to copy blocks and its children */

int main(int argc,char *argv[])
{
    if (argc !=2){
        fprintf(stderr, "usage: %s <disk_frag>\n",argv[0]);
        return 1;
    }
    FILE *in = fopen(argv[1],"rb");/* Opening the fragmented file */
    if(!in){
        perror("open");
        return 1;
    }
    fseek(in,0,SEEK_END);
    long size=ftell(in);
    rewind(in); /* To find the size of the file  */
    unsigned char *frag = malloc(size);
    unsigned char *defrag = calloc(1,size);/* loading disk into memory */
    fread(frag,1,size,in);
    fclose(in);

    struct superblock sb;
    unsigned char *s = frag+512;
    sb.blocksize = LE_read(s+0);
    sb.inode_offset=LE_read(s+4);
    sb.data_offset=LE_read(s+8);
    sb.swap_offset=LE_read(s+12);
    sb.free_inode=LE_read(s+16);
    sb.free_block=LE_read(s+20);/* Reading the superblock */
    int blocksize= sb.blocksize;
    int i_region= 1024;
    int d_region= 1024+ sb.data_offset*blocksize;
    int inode_size = sizeof(struct inode);
    int nos_inode= (d_region-i_region)/inode_size;
    
    memcpy(defrag,frag,1024);/* Copying the boot+super block */
    int nfree=0;
    for(int i=0; i<nos_inode;i++)
    {
        unsigned char *iptr = frag+i_region+ i*inode_size;
        struct inode node;
        memcpy(&node,iptr,inode_size);
        if(node.nlink==0){
            memcpy(defrag+i_region+i*inode_size,iptr,inode_size);/* inode free, copy the entire block  */
            continue;
        }
        for(int j=0;j<N_DBLOCKS;j++){
            if(node.dblocks[j]==-1){
                break;
            }
            node.dblocks[j]=blockcopy(frag,defrag,node.dblocks[j],0,&nfree,d_region,blocksize);
        }/* Direct Blocks */
        for(int k=0;k<N_IBLOCKS;k++){
            if(node.iblocks[k]==-1){
                continue;
            }
            node.iblocks[k]=blockcopy(frag,defrag,node.iblocks[k],1,&nfree,d_region,blocksize);
        }/* Indirect Blocks */
            if(node.i2block!=-1)
            {
                node.i2block=blockcopy(frag,defrag,node.i2block,2,&nfree,d_region,blocksize);
            }
            /* 2Indirect Blocks */
         if(node.i3block!=-1)
            {
                node.i3block=blockcopy(frag,defrag,node.i3block,3,&nfree,d_region,blocksize);
            }/* 3Indirect Blocks */
        memcpy(defrag+i_region+i*inode_size,&node,inode_size);
    }
    int tot_blks = sb.swap_offset-sb.data_offset;
    int free_1st = nfree;
    for(int i=free_1st; i<tot_blks;i++){
        unsigned char *p= defrag+d_region+i*blocksize;
        int nxt;
        if(i==tot_blks-1){
            nxt=-1;
        }
        else{
            nxt = i+1;
        }
        LE_write(p,nxt);
    }/* Creating the free list */
    sb.free_block = free_1st;

    unsigned char *dp= defrag + 512;
    LE_write(dp+0,sb.blocksize);
    LE_write(dp+4,sb.inode_offset);
    LE_write(dp+8,sb.data_offset);
    LE_write(dp+12,sb.swap_offset);
    LE_write(dp+16,sb.free_inode);
    LE_write(dp+20,sb.free_block);/* Rewriting the superblock */

    long swp_region = 1024 +sb.swap_offset*blocksize;
    memcpy(defrag+swp_region,frag + swp_region,size-swp_region);/* adding the swap region(unchanged) */
    FILE *out = fopen("disk_defrag","wb");
    fwrite(defrag,1,size,out);/* add from defrag to disk_defrag */
    fclose(out);
    printf("defragmentation completed to file => disk_defrag\n");
    free(frag);
    free(defrag);
    return 0;
}