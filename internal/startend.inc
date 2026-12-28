  if (eflags & REG_STARTEND) {
    if (!nmatch || !pmatch || pmatch[0].rm_so < 0 || pmatch[0].rm_eo < pmatch[0].rm_so)
      return REG_NOMATCH;
    regoff_t start=pmatch[0].rm_so, len=pmatch[0].rm_eo-start;
    char *sub=malloc(len+1);
    if (!sub) return REG_ESPACE;
    memcpy(sub,string+start,len);
    sub[len]=0;
    int flags=eflags & ~REG_STARTEND;
    if (start) flags|=REG_NOTBOL;
    int result=regexec(preg,sub,nmatch,pmatch,flags);
    free(sub);
    if (!result && !(((tre_tnfa_t *)preg->TRE_REGEX_T_FIELD)->cflags & REG_NOSUB))
      for (size_t i=0;i<nmatch;i++) if (pmatch[i].rm_so>=0) {
        pmatch[i].rm_so+=start;
        pmatch[i].rm_eo+=start;
      }
    return result;
  }
