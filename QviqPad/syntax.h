// IDs are also used in syntax.blood and persisted in drafts. Append only.
static const struct { const WCHAR *name,*suffixes; } languages[]={
 {L"Автоматически",L""},{L"Обычный текст",L""},
 {L"Python",L"|py|pyw|pyi|"},
 {L"JavaScript",L"|js|jsx|cjs|mjs|"},
 {L"TypeScript",L"|ts|tsx|mts|cts|"},
 {L"C++",L"|cc|cpp|cxx|hpp|hh|hxx|h|"},
 {L"C#",L"|cs|csx|"},
 {L"Blood",L"|blood|"},
 {L"Java",L"|java|"},
 {L"Go",L"|go|"},
 {L"Rust",L"|rs|"},
 {L"C",L"|c|"},
 {L"HTML / XML",L"|html|htm|xml|xsl|xsd|svg|csproj|vue|svelte|"},
 {L"CSS",L"|css|scss|sass|less|"},
 {L"JSON",L"|json|jsonc|jsonl|"},
 {L"SQL",L"|sql|"},
 {L"Shell",L"|sh|bash|zsh|fish|"},
 {L"PowerShell",L"|ps1|psm1|psd1|"},
 {L"Lua",L"|lua|"},
 {L"PHP",L"|php|phtml|"},
 {L"Kotlin",L"|kt|kts|"}
};
#define LANGUAGE_COUNT ((int)ARRAYSIZE(languages))
static HMENU langMenu;
static int language(void){
 if(page->mode)return page->mode;
 const WCHAR *p=wcsrchr(path,L'.');
 if(!p||!p[1]||wcslen(p)>12)return 1;
 WCHAR ext[16];swprintf_s(ext,16,L"|%s|",p+1);_wcslwr_s(ext,16);
 for(int i=2;i<LANGUAGE_COUNT;i++)if(wcsstr(languages[i].suffixes,ext))return i;
 return 1;
}
static void languageMenu(HMENU parent,const WCHAR *name){
 langMenu=CreatePopupMenu();
 static const int order[]={0,1,2,7,11,5,6,13,9,12,8,3,14,20,18,19,17,10,16,15,4};
 for(int i=0;i<ARRAYSIZE(order);i++){
  if(i==2||i==3)AppendMenuW(langMenu,MF_SEPARATOR,0,NULL);
  AppendMenuW(langMenu,MF_STRING,3000+order[i],languages[order[i]].name);
 }
 AppendMenuW(parent,MF_POPUP,(UINT_PTR)langMenu,name);
}
static COLORREF tokenColor(int tag){
 static const COLORREF night[]={0,RGB(202,161,255),RGB(143,224,174),RGB(255,181,122),
  RGB(144,164,190),RGB(124,195,255),RGB(93,220,217),RGB(247,208,123),RGB(255,147,179)};
 static const COLORREF day[]={0,RGB(128,47,177),RGB(16,122,73),RGB(172,71,10),
  RGB(92,111,139),RGB(24,83,201),RGB(0,113,128),RGB(141,86,8),RGB(184,40,91)};
 return tag>0&&tag<ARRAYSIZE(day)?(dark?night:day)[tag]:ink();
}

static ITextDocument *model(void);
static int paintingCode;
static void recolorSoon(int changed){
 if(!edit||paintingCode||!page)return;
 if(changed)page->relex=1;
 if(page->language>=2)SetTimer(win,62,changed?75:35,NULL);
}

// Use independent TOM ranges. Never select text or add a formatting operation
// to undo history. Suppress edit notifications for the entire transaction.
static void applyColors(const BYTE *tags,int from,int n){
 ITextDocument *doc=model();
 if(!doc)return;
 long depth=0;
 int modified=(int)send(EM_GETMODIFY,0,0);
 paintingCode=1;
 DWORD events=(DWORD)send(EM_SETEVENTMASK,0,0);
 ITextDocument_Undo(doc,tomSuspend,NULL);
 ITextDocument_Freeze(doc,&depth);
 if(!tags){
  CHARFORMAT2W cf={0};cf.cbSize=sizeof(cf);cf.dwMask=CFM_COLOR;cf.crTextColor=ink();
  send(EM_SETCHARFORMAT,SCF_ALL,&cf);
  send(EM_SETCHARFORMAT,SCF_DEFAULT,&cf);
 }else{
  ITextRange *range=NULL;
  if(SUCCEEDED(ITextDocument_Range(doc,0,0,&range))&&range){
   for(int i=from;i<n;){
    int j=i+1;
    while(j<n&&tags[j]==tags[i])j++;
    ITextFont *font=NULL;
    if(SUCCEEDED(ITextRange_SetRange(range,page->offset+i,page->offset+j))&&
       SUCCEEDED(ITextRange_GetFont(range,&font))&&font){
     long color=0;
     COLORREF wanted=tokenColor(tags[i]);
     if(FAILED(ITextFont_GetForeColor(font,&color))||color!=(long)wanted)
      ITextFont_SetForeColor(font,(long)wanted);
     ITextFont_Release(font);
    }
    i=j;
   }
   ITextRange_Release(range);
  }
 }
 ITextDocument_Unfreeze(doc,&depth);
 ITextDocument_Undo(doc,tomResume,NULL);
 ITextDocument_Release(doc);
 send(EM_SETMODIFY,modified,0);
 send(EM_SETEVENTMASK,0,events);
 paintingCode=0;
}

// Limit work on long documents to the viewport, with prefix context for
// block comments and multiline strings. Keep all indices in UTF-16 units.
int bp_syntax(void){
 KillTimer(win,62);
 int mode=language();
 if(mode!=page->language){
  if(page->language>=2)applyColors(NULL,0,0);
  page->language=mode;page->relex=1;status();
 }
 if(mode<2)return 0;
 int len=length(),start=0,end=len;
 if(len>8192){
  RECT rc;GetClientRect(edit,&rc);
  POINTL a={1,1},b={max(1,rc.right-2),max(1,rc.bottom-2)};
  int top=(int)send(EM_CHARFROMPOS,0,&a),bottom=(int)send(EM_CHARFROMPOS,0,&b);
  start=max(0,top-512);
  end=min(len,max(top+2048,bottom+512));
  end=min(end,start+32768);
 }
 if(!page->relex&&page->start==start&&page->end==end)return 0;
 page->relex=0;page->start=start;page->end=end;page->offset=max(0,start-16384);
 return end-page->offset;
}
int bp_lex_text(BYTE *dst,size_t n){
 if(!n||n>49152)return 0;
 WCHAR *buf=malloc((n+2)*sizeof(WCHAR));if(!buf)return 0;
 TEXTRANGEW tr={{page->offset,page->end},buf};
 int got=(int)send(EM_GETTEXTRANGE,0,&tr);
 if(got==(int)n)for(size_t i=0;i<n;i++)dst[i]=buf[i]<128?(BYTE)buf[i]:128;
 free(buf);return got==(int)n?page->language:0;
}
void bp_colors(const BYTE *tags,size_t n){
 if(n&&n==page->end-page->offset)applyColors(tags,page->start-page->offset,(int)n);
}

// A source file starting with an RTF signature is still literal text.
typedef struct { const BYTE *ptr; size_t left; } PlainInput;
static DWORD CALLBACK supplyPlain(DWORD_PTR cookie,LPBYTE buf,LONG cap,LONG *read){
 PlainInput *s=(PlainInput*)cookie;
 *read=(LONG)min(s->left,(size_t)cap);
 memcpy(buf,s->ptr,*read);s->ptr+=*read;s->left-=*read;
 return 0;
}

