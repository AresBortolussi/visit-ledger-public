#include "visitio.h"
#include "ape.h"
#include "../third_party/yyjson/yyjson.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

int visitio_field_index(char *name);
static int write_row(yyjson_val *object,FILE *out,char *error,size_t size) {
 if(!yyjson_is_obj(object)||yyjson_obj_size(object)!=6){snprintf(error,size,"JSON visit requires six fields");return 0;}
 char row[6][APE_FIELD];int seen=0;size_t i,n;yyjson_val *key,*value;
 yyjson_obj_foreach(object,i,n,key,value) {
  size_t length=yyjson_get_len(key);const char *text=yyjson_get_str(key);char name[APE_FIELD];
  if(length>=APE_FIELD||strlen(text)!=length){snprintf(error,size,"invalid JSON key");return 0;}
  memcpy(name,text,length+1);int index=visitio_field_index(name);
  if(index<0||(seen&(1<<index))){snprintf(error,size,"unknown or duplicate JSON field");return 0;}
  seen|=1<<index;
  if(!yyjson_is_str(value)&&!(index>=4&&yyjson_is_raw(value))){snprintf(error,size,"JSON field requires text or numeric amount");return 0;}
  text=yyjson_is_str(value)?yyjson_get_str(value):yyjson_get_raw(value);length=yyjson_get_len(value);
  if(length>=APE_FIELD||strlen(text)!=length){snprintf(error,size,"JSON field too long or NUL");return 0;}
  memcpy(row[index],text,length+1);
 }
 if(!visitio_normalize(row,error,size))return 0;
 for(int j=0;j<6;j++){csv_cell(out,row[j]);fputc(j==5?'\n':',',out);}return !ferror(out);
}
static int parse(char *text,size_t length,int lines,FILE *output,size_t *records,void *pool,size_t pool_size,char *error,size_t size) {
 /* Lexical depth bound before parsing; syntax is validated exclusively by yyjson. */
 int depth=0,string=0,escape=0;
 for(size_t i=0;i<length;i++){
  char ch=text[i];if(string){if(escape)escape=0;else if(ch=='\\')escape=1;else if(ch=='"')string=0;}
  else if(ch=='"')string=1;else if(ch=='['||ch=='{'){if(++depth>64){snprintf(error,size,"JSON depth exceeds 64");return 0;}}
  else if(ch==']'||ch=='}')depth--;
 }
 yyjson_alc allocator;yyjson_alc_pool_init(&allocator,pool,pool_size);
 yyjson_read_err e;yyjson_doc *doc=yyjson_read_opts(text,length,YYJSON_READ_NUMBER_AS_RAW,&allocator,&e);
 if(!doc){snprintf(error,size,"JSON parse error at %zu: %s",e.pos,e.msg);return 0;}
 yyjson_val *root=yyjson_doc_get_root(doc);int valid=1;
 if(lines){if(++*records>1000000)valid=0;else valid=write_row(root,output,error,size);}
 else {
  if(yyjson_is_obj(root)) {
   /* Strict envelope: avoids silently discarding metadata or duplicate keys. */
   if(yyjson_obj_size(root)!=1){snprintf(error,size,"JSON envelope requires exactly one visits/records/data key");valid=0;}
   else {yyjson_obj_iter iter=yyjson_obj_iter_with(root);yyjson_val *key=yyjson_obj_iter_next(&iter);
    const char *name=yyjson_get_str(key);
    if(strcmp(name,"visits")&&strcmp(name,"records")&&strcmp(name,"data")){snprintf(error,size,"unknown JSON envelope");valid=0;}
    else root=yyjson_obj_iter_get_val(key);
   }
  }
  if(valid&&!yyjson_is_arr(root)){snprintf(error,size,"JSON requires a visit array");valid=0;}
  if(valid){size_t i,n;yyjson_val *value;yyjson_arr_foreach(root,i,n,value){
   if(++*records>1000000){snprintf(error,size,"too many records");valid=0;break;}
   if(!write_row(value,output,error,size)){valid=0;break;}
  }}
 }
 yyjson_doc_free(doc);return valid;
}
int visitio_json(FILE *input,FILE *output,int lines,char *error,size_t size) {
 if(!input||!output||!error||!size)return 0;
 *error=0;size_t capacity=64000001,used=0,records=0;char *text=malloc(capacity);
 const size_t pool_size=128000000;void *pool=malloc(pool_size);
 if(!text||!pool){free(text);free(pool);snprintf(error,size,"out of memory");return 0;}
 used=fread(text,1,capacity,input);int valid=used<capacity&&!ferror(input);
 if(!valid){snprintf(error,size,"JSON input exceeds 64 MB or read failed");goto done;}
 char *start=text;size_t length=used;
 if(length>=3&&!memcmp(start,"\xef\xbb\xbf",3)){start+=3;length-=3;}
 fputs("restaurant,date,time,name,cost,vote\n",output);
 if(!lines)valid=parse(start,length,0,output,&records,pool,pool_size,error,size);
 else {
  char *end=start+length;
  while(valid&&start<end){char *newline=memchr(start,'\n',(size_t)(end-start));char *stop=newline?newline:end;
   char *first=start;while(first<stop&&isspace((unsigned char)*first))first++;
   if(first<stop)valid=parse(first,(size_t)(stop-first),1,output,&records,pool,pool_size,error,size);
   start=newline?newline+1:end;
  }
 }
 done:free(pool);free(text);return valid&&!ferror(output);
}
