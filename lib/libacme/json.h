JSON* jalloc(int);
JSONEl* jealloc(JSONEl*);
JSON* jstr(char*);
JSON* jstrdup(char*);
void jappend(JSON*, char*, JSON*);
void jarray(JSON*, JSON*);
void jappendstr(JSON*, char*, char*);

char* jgetstr(JSON*, char*);

// acme stuff
char* json_fmt_signed(char*, char*, char*, char*);
char* json_fmt_header_rsa(char*, char*);
char* json_fmt_protected_rsa(char*, char*, char*);
char *json_fmt_thumb_rsa(char*, char*);
char *json_fmt_newcert(char*);
char *json_fmt_newauthz(char*, char*);
char *json_fmt_challenge(char*, char*);

typedef struct ACMEChallenge ACMEChallenge;
struct ACMEChallenge {
	char *uri;
	char *token;
	ulong retries;
	int status;
};

ACMEChallenge *json_parse_challenge(char*,char*);
void challengefree(ACMEChallenge*);
