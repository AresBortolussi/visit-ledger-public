#include "visitio.h"
#include "ape.h"
#include <ctype.h>
#include <string.h>

int csv_record_delimited(FILE *, char [6][APE_FIELD], char *, size_t, int);
int visitio_supports(const char *type) {
  return !strcmp(type,"csv") || !strcmp(type,"tsv") || !strcmp(type,"txt") || !strcmp(type,"json") || !strcmp(type,"jsonl") || !strcmp(type,"ndjson");
}
int visitio_field_index(char *name) {
  static const char *aliases[6][7] = {
    {"restaurant","location","locale","ristorante","venue",NULL},
    {"date","data","giorno","data_visita",NULL},
    {"time","ora","orario",NULL},
    {"name","nome","cliente","persona","nominativo",NULL},
    {"cost","price","prezzo","costo","importo","spesa",NULL},
    {"vote","voto","rating","valutazione","punteggio",NULL}};
  char *start=name;
  while (isspace((unsigned char)*start)) start++;
  size_t n=strlen(start);
  while (n && isspace((unsigned char)start[n-1])) start[--n]=0;
  for (char *p=start;*p;p++) *p=(char)tolower((unsigned char)*p);
  for (int i=0;i<6;i++) for (int j=0;aliases[i][j];j++)
    if (!strcmp(start,aliases[i][j])) return i;
  return -1;
}
int visitio_delimited(FILE *input, FILE *output, int delimiter, char *error, size_t size) {
  if (!input || !output || !error || !size) return 0;
  *error=0;
  if (delimiter!=',' && delimiter!='\t' && delimiter!=';' && delimiter!='|') {
    snprintf(error,size,"unsupported delimiter");return 0;
  }
  /* Optional UTF-8 BOM, without consuming any non-BOM byte. */
  int a=fgetc(input);
  if (a==0xef) {
    if (fgetc(input)!=0xbb || fgetc(input)!=0xbf) {
      snprintf(error,size,"invalid UTF-8 BOM");return 0;
    }
  } else if (a!=EOF) ungetc(a,input);
  char row[6][APE_FIELD];int map[6], seen=0;
  if (csv_record_delimited(input,row,error,size,delimiter)!=1) {
    if (!*error) snprintf(error,size,"missing input header");
    return 0;
  }
  for (int i=0;i<6;i++) {
    map[i]=visitio_field_index(row[i]);
    if (map[i]<0 || (seen&(1<<map[i]))) {
      snprintf(error,size,"unknown or duplicate input header");return 0;
    }
    seen|=1<<map[i];
  }
  fputs("restaurant,date,time,name,cost,vote\n",output);
  size_t rows=0;int status;
  while ((status=csv_record_delimited(input,row,error,size,delimiter))==1) {
    if (++rows>1000000) {snprintf(error,size,"too many records");return 0;}
    char ordered[6][APE_FIELD];
    for(int i=0;i<6;i++) strcpy(ordered[map[i]],row[i]);
    if(!visitio_normalize(ordered,error,size))return 0;
    for (int target=0;target<6;target++) {
      csv_cell(output,ordered[target]);
      fputc(target==5?'\n':',',output);
    }
  }
  if (status<0 || ferror(output)) {
    if (status>=0) snprintf(error,size,"output write failed");
    return 0;
  }
  return 1;
}
