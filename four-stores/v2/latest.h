// SPDX-License-Identifier: GPL-3.0-or-later
// GitHub's canonical latest redirect supplies a display tag only. It never
// changes the approved download endpoint or the compiled SHA-256 list.
static char latest[32];
static int safe_tag(const char *tag) {
    return tag && *tag && strlen(tag)<sizeof latest &&
        strspn(tag,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_+")==strlen(tag);
}
static void check_latest(const Release *r) {
    char url[256],prefix[256];
    latest[0]=0;
    snprintf(prefix,sizeof prefix,"https://github.com/%s/releases/tag/",r->app.repository);
    snprintf(url,sizeof url,"https://github.com/%s/releases/latest",r->app.repository);
    CURL *c=curl_easy_init();
    if(!c) return;
    struct curl_blob ca={.data=(void*)hk_cacert_pem,.len=hk_cacert_pem_len,.flags=CURL_BLOB_COPY};
    curl_easy_setopt(c,CURLOPT_URL,url);
    curl_easy_setopt(c,CURLOPT_NOBODY,1L);
    curl_easy_setopt(c,CURLOPT_CAINFO_BLOB,&ca);
    curl_easy_setopt(c,CURLOPT_USERAGENT,"HiddenKernelLab-Stores/2.0");
    curl_easy_setopt(c,CURLOPT_TIMEOUT,8L);
    char *next=NULL;
    long status=0;
    if(curl_easy_perform(c)==CURLE_OK &&
       curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&status)==CURLE_OK && status==302 &&
       curl_easy_getinfo(c,CURLINFO_REDIRECT_URL,&next)==CURLE_OK && next &&
       !strncmp(next,prefix,strlen(prefix))) {
        const char *tag=next+strlen(prefix);
        if(safe_tag(tag)) strcpy(latest,tag);
    }
    curl_easy_cleanup(c);
}
