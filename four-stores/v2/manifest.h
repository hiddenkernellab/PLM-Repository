// SHA-256 from the verified archives in Stores audit runs 49144486058 and 49144544672.
typedef struct { const char *path,*sha; } Member;
static const Member manifest[2][20]={
    {
        {"assets/banner.txt","13368e19cae01d15cc8f25fbb6930e56d9e682728fe600ae079480f09604088c"},
        {"assets/cacert-source.json","bca408680069f703d6e22ad0f52dc5d80a9cacdfffedd30e236e406e2449e2e2"},
        {"assets/cacert.pem","a41b5d356aea97a529fe27e0f7316d2f9d946d75927476cf9cf1b90637d00505"},
        {"assets/licenses/GPL-3.0.txt","3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986"},
        {"assets/licenses/MPL-2.0.txt","fab3dd6bdab226f1c08630b1dd917e11fcb4ec5e1e020e2c16f83a0a13863e85"},
        {"assets/licenses/OpenSSL.txt","7d5450cb2d142651b8afa315b5f238efc805dad827d91ba367d8516bc9d49e7a"},
        {"assets/licenses/curl.txt","e18f1989333b70044b2adfb7dc2f905d0119dbdcac3bc9f4bc9d540e3a29de5b"},
        {"assets/licenses/libpsl.txt","322392e6001b2b3b0fca705dc9f11f26e12441188ecde50eb1d22909980b2925"},
        {"assets/licenses/miniz.txt","6f20fa7672b00e2e975c291df737cf227addf3ad32e36fef3fe0f416e4664d3d"},
        {"assets/licenses/nlohmann-json-MIT.txt","86b998c792894ccb911a1cb7994f7a9652894e7a094c0b5e45be2f553f45cf14"},
        {"assets/licenses/zlib.txt","e32ff4e00d9d94930537635291da39e7e612703334bf6fde8c7f1686fe8a45a2"},
        {"assets/licenses/zstd.txt","7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8"},
        {"eboot.bin","48d46031073bf10a72a7f3454e0ab3adc2d3a0532fd03f171ed26b265d59751f"},
        {"sce_module/libc.prx","e6ff45d16adf687855cc3b33b0c8a4132b6504360b221e0a34c7e99fb3ba0036"},
        {"sce_sys/icon0.png","b1c63729243d1c16cc837e04ab81a556c599d8eda9f64159ec024ef33530897a"},
        {"sce_sys/param.json","ada6e63d5148c60b88c225852397548b5496e6e6ea087a4fa31b55d7d0bb7cba"},
        {"sce_sys/pic0.dds","7d44477ebb0c95a667e076cebc1d0482298df8d795f81f153a6da5224128d96b"},
        {"sce_sys/pic1.dds","59773e85ea5ba0076df6b49f61797a26cf620ad818d4ea647cfdc7ca9e505c1a"},
        {"sce_sys/snd0.at9","51309ebd2e010421a0078980ae4994dbf6cd571e9c2ac548583147605b3918cf"},
    },
    {
        {"assets/banner.txt","13368e19cae01d15cc8f25fbb6930e56d9e682728fe600ae079480f09604088c"},
        {"assets/cacert-source.json","bca408680069f703d6e22ad0f52dc5d80a9cacdfffedd30e236e406e2449e2e2"},
        {"assets/cacert.pem","a41b5d356aea97a529fe27e0f7316d2f9d946d75927476cf9cf1b90637d00505"},
        {"assets/licenses/GPL-3.0.txt","3972dc9744f6499f0f9b2dbf76696f2ae7ad8af9b23dde66d6af86c9dfb36986"},
        {"assets/licenses/MPL-2.0.txt","fab3dd6bdab226f1c08630b1dd917e11fcb4ec5e1e020e2c16f83a0a13863e85"},
        {"assets/licenses/OpenSSL.txt","7d5450cb2d142651b8afa315b5f238efc805dad827d91ba367d8516bc9d49e7a"},
        {"assets/licenses/curl.txt","e18f1989333b70044b2adfb7dc2f905d0119dbdcac3bc9f4bc9d540e3a29de5b"},
        {"assets/licenses/libpsl.txt","322392e6001b2b3b0fca705dc9f11f26e12441188ecde50eb1d22909980b2925"},
        {"assets/licenses/miniz.txt","6f20fa7672b00e2e975c291df737cf227addf3ad32e36fef3fe0f416e4664d3d"},
        {"assets/licenses/zlib.txt","e32ff4e00d9d94930537635291da39e7e612703334bf6fde8c7f1686fe8a45a2"},
        {"assets/licenses/zstd.txt","7055266497633c9025b777c78eb7235af13922117480ed5c674677adc381c9d8"},
        {"eboot.bin","029b22fa98e6c64392fcce779490dfeb608e0b09e4ffbadf475884367090fc21"},
        {"sce_module/libc.prx","e6ff45d16adf687855cc3b33b0c8a4132b6504360b221e0a34c7e99fb3ba0036"},
        {"sce_sys/icon0.png","b1c63729243d1c16cc837e04ab81a556c599d8eda9f64159ec024ef33530897a"},
        {"sce_sys/param.json","8c41488ad60f8f0283d0d2c806aedf4f71fb24ff3da549eed205423cf6a0671b"},
        {"sce_sys/pic0.dds","7d44477ebb0c95a667e076cebc1d0482298df8d795f81f153a6da5224128d96b"},
        {"sce_sys/pic1.dds","59773e85ea5ba0076df6b49f61797a26cf620ad818d4ea647cfdc7ca9e505c1a"},
        {"sce_sys/snd0.at9","51309ebd2e010421a0078980ae4994dbf6cd571e9c2ac548583147605b3918cf"},
    },
};
static int tree_version(const char *dir) {
    char p[1200],hash[65];
    if(real_kind(dir)!=2) return -1;
    for(int v=0;v<2;v++) {
        int ok=1;
        for(const Member *m=manifest[v];m->path;m++) {
            if(snprintf(p,sizeof p,"%s/%s",dir,m->path)>=(int)sizeof p) return -1;
            for(char *q=p+strlen(dir)+1;*q;q++) if(*q=='/') {
                *q=0;
                if(real_kind(p)!=2) return -1;
                *q='/';
            }
            if(real_kind(p)!=1 || file_sha(p,hash) || strcmp(hash,m->sha)) {ok=0;break;}
        }
        if(ok) return v;
    }
    return -1;
}
