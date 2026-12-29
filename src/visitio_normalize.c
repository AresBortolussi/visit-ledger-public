#define _XOPEN_SOURCE 700
#include "visitio.h"
#include "ape.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#ifdef _WIN32
/* The Windows C runtime has no strptime; only the patterns used below are needed. */
static char *strptime(const char *text,const char *pattern,struct tm *date) {
 for(;*pattern;pattern++) {
  if(*pattern!='%'){if(*text++!=*pattern)return NULL;continue;}
  char field=*++pattern;int value=0,digits=0,most=field=='Y'?4:2;
  while(digits<most&&isdigit((unsigned char)*text)){value=value*10+(*text++-'0');digits++;}
  if(!digits)return NULL;
  int low=0,high=9999;
  if(field=='d'){low=1;high=31;}else if(field=='m'){low=1;high=12;}
  else if(field=='H')high=23;else if(field=='M')high=59;else if(field=='S')high=60;
  if(value<low||value>high)return NULL;
  if(field=='Y')date->tm_year=value-1900;else if(field=='m')date->tm_mon=value-1;else if(field=='d')date->tm_mday=value;
 }
 union{const char *in;char *out;}rest={.in=text};return rest.out;
}
#endif

static void trim(char *s) {
 char *start=s;while(isspace((unsigned char)*start))start++;
 memmove(s,start,strlen(start)+1);size_t n=strlen(s);
 while(n&&isspace((unsigned char)s[n-1]))s[--n]=0;
}
static int decimal(char *text,int cost) {
 trim(text);size_t n=strlen(text);if(n>128)return 0;
 if(cost) {
  if(!strncasecmp(text,"EUR",3))memmove(text,text+3,strlen(text+3)+1);
  else if(!strncmp(text,"€",3))memmove(text,text+3,strlen(text+3)+1);
  trim(text);n=strlen(text);
  if(n>=3&&(!strcasecmp(text+n-3,"EUR")||!strcmp(text+n-3,"€")))text[n-3]=0;
  trim(text);
 }
 char *dot=strrchr(text,'.'),*comma=strrchr(text,',');
 if(dot&&comma) {
  char separator=dot>comma?',':'.';char *last=dot>comma?dot:comma;
  size_t group=0;int first=1;
  for(char *p=text;p<last;p++) {
   if(*p==separator){if(!group||(first?group>3:group!=3))return 0;first=0;group=0;}
   else {if(!isdigit((unsigned char)*p))return 0;group++;}
  }
  if(first||group!=3||strlen(last+1)<1||strlen(last+1)>2)return 0;
  char *write=text;
  for(char *p=text;*p;p++)if(*p!=separator)*write++=*p;
  *write=0;
 }
 for(char *p=text;*p;p++)if(*p==',')*p='.';
 char digits[129];int length=0,scale=0,point=0,negative=0;char *p=text;
 if(*p=='+'||*p=='-'){negative=*p=='-';p++;}
 while(*p&&*p!='e'&&*p!='E') {
  if(*p=='.'){if(point)return 0;point=1;}
  else {if(!isdigit((unsigned char)*p)||length>=128)return 0;digits[length++]=*p;if(point)scale++;}
  p++;
 }
 if(!length)return 0;
 if(*p){char *end;long exponent=strtol(p+1,&end,10);if(end==p+1||*end||exponent< -256||exponent>256)return 0;scale-=(int)exponent;}
 int allzero=1;for(int i=0;i<length;i++)if(digits[i]!='0')allzero=0;
 if(negative&&!allzero)return 0;
 while(length>1&&digits[0]=='0'){memmove(digits,digits+1,(size_t)--length);}
 if(cost){while(scale>2&&length&&digits[length-1]=='0'){length--;scale--;}if(scale>2)return 0;}
 else if(scale>12)return 0;
 if(allzero){strcpy(text,cost?"0.00":"0");return 1;}
 int whole=length-scale;if(whole>(cost?8:1))return 0;
 char canonical[256];size_t out=0;
 if(whole<=0){canonical[out++]='0';canonical[out++]='.';for(int i=0;i< -whole;i++)canonical[out++]='0';for(int i=0;i<length;i++)canonical[out++]=digits[i];}
 else {
  for(int i=0;i<whole;i++)canonical[out++]=i<length?digits[i]:'0';
  if(scale>0){canonical[out++]='.';for(int i=whole;i<length;i++)canonical[out++]=digits[i];}
 }
 canonical[out]=0;
 if(cost){char *fraction=strchr(canonical,'.');if(!fraction){strcat(canonical,".00");}else if(strlen(fraction)==2)strcat(canonical,"0");}
 if(strlen(canonical)>=APE_FIELD)return 0;
 strcpy(text,canonical);return 1;
}
int visitio_normalize(char row[6][APE_FIELD],char *error,size_t size) {
 for(int i=0;i<6;i++)trim(row[i]);
 struct tm date={0};char *end=NULL;
 const char *patterns[]={"%Y-%m-%d","%d-%m-%Y","%d/%m/%Y","%Y-%m-%dT%H:%M:%S"};
 for(size_t i=0;i<4;i++){memset(&date,0,sizeof(date));end=strptime(row[1],patterns[i],&date);if(end&&!*end)break;end=NULL;}
 if(!end){snprintf(error,size,"invalid date");return 0;}
 char formatted[32];snprintf(formatted,sizeof(formatted),"%04d-%02d-%02d",date.tm_year+1900,date.tm_mon+1,date.tm_mday);
 if(!valid_date(formatted)){snprintf(error,size,"invalid date");return 0;}strcpy(row[1],formatted);
 int hour,minute;char trailing;
 size_t time_length=strlen(row[2]);
 if(time_length<3||time_length>5){snprintf(error,size,"invalid time");return 0;}
 for(size_t i=0;i<time_length;i++)if(row[2][i]!=':'&&!isdigit((unsigned char)row[2][i])){snprintf(error,size,"invalid time");return 0;}
 if(sscanf(row[2],"%d:%d%c",&hour,&minute,&trailing)!=2||hour<0||hour>23||minute<0||minute>59){snprintf(error,size,"invalid time");return 0;}
 snprintf(row[2],APE_FIELD,"%02d:%02d",hour,minute);
 if(!decimal(row[4],1)||!decimal(row[5],0)){snprintf(error,size,"invalid localized decimal");return 0;}
 Visit v;
 if(!parse_visit(row,&v,error,size))return 0;
 free(v.restaurant);free(v.date);free(v.time);free(v.name);return 1;
}
