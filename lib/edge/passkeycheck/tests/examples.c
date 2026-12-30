#include "lib/edge/passkeycheck/tests/examples.h"

const passkeycheck_example passkeycheck_examples[PASSKEYCHECK_EXAMPLES] = {
    {.name = "no attestation",
     .made_challenge =
         "00c30fb78531c464d2b6771dab8d7b603c01162f2fa486bea70f283ae556e130",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"AMMPt4UxxGTStncdq417YDwBFi8vpIa-pw8oOuVW4TA\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":false,\"extraData\":\"clientDataJSON may be extended with"
         " additional fields in the future, such as this: BkQeDjdcTBrXBiAwJTLE5Q\"}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b559000000008446ccb9ab1db374750b2367ff"
         "6f3a1f0020f91f391db4c9b2fde0ea70189cba3fb63f579ba6122b33ad94ff3ec330084be4a5010203262001215820afefa1"
         "6f97ca9b2d23eb86ccb64098d20db90856062eb249c33a9b672f26df61225820930a56b87a2fca66334b03458abf879717c1"
         "2cc68ed73290af2e2664796b9220",
     .used_challenge =
         "39c0e7521417ba54d43e8dc95174f423dee9bf3cd804ff6d65c857c9abf4d408",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"OcDnUhQXulTUPo3JUXT0I97pvzzYBP9tZchXyav01Ag\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":false}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b51900000000",
     .signature =
         "3046022100f50a4e2e4409249c4a853ba361282f09841df4dd4547a13a87780218deffcd380221008480ac0f0b93538174f5"
         "75bf11a1dd5d78c6e486013f937295ea13653e331e87",
     .framed = false},
    {.name = "self attestation",
     .made_challenge =
         "7869c2b772d4b58eba9378cf8f29e26cf935aa77df0da89fa99c0bdc0a76f7e5",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"eGnCt3LUtY66k3jPjynibPk1qnffDaifqZwL3Ap29-U\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":false,\"extraData\":\"clientDataJSON may be extended with"
         " additional fields in the future, such as this: U9hTXvKE2URkMnb_0xYHVg\"}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b55d00000000df850e09db6afbdfab51697791"
         "506cfc0020455ef34e2043a87db3d4afeb39bbcb6cc32df9347c789a865ecdca129cbef58ca5010203262001215820eb151c"
         "8176b225cc651559fecf07af450fd85802046656b34c18f6cf193843c5225820927b8aa427a2be1b8834d233a2d34f61f13b"
         "fd44119c325d5896e183fee484f2",
     .used_challenge =
         "4478a10b1352348dd160c1353b0d469b5db19eb91c27f7dfa6fed39fe26af20b",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"RHihCxNSNI3RYME1Ow1Gm12xnrkcJ_ffpv7Tn-Jq8gs\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":false,\"extraData\":\"clientDataJSON may be extended with ad"
         "ditional fields in the future, such as this: gTb53rz6EhSWomXGzimC1Q\"}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50900000000",
     .signature =
         "304402203310b9431903c401f1be2bdc8d23a4007682dbbddcf846994947b7f465daf84002204e94dd00047b316061b3b997"
         "72b7efd95994a83ef584b3b6b825ea3550251b66",
     .framed = false},
    {.name = "crossOrigin",
     .made_challenge =
         "3be5aacd03537142472340ab5969f240f1d87716e20b6807ac230655fa4b3b49",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"O-WqzQNTcUJHI0CrWWnyQPHYdxbiC2gHrCMGVfpLO0k\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":true,\"extraData\":\"clientDataJSON may be extended with "
         "additional fields in the future, such as this: zZquEtDR9DWqpW5tBWTFug\"}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b54500000000883f4f6014f19c09d87aa38123"
         "be48d000206e1050c0d2ca2f07c755cb2c66a74c64fa43065c18f938354d9915db2bd5ce57a501020326200121582022200a"
         "473f90b11078851550d03b4e44a2279f8c4eca27b3153dedfe03e4e97d225820cbd0be95e746ad6f5a8191be11756e4c0420"
         "e72f65b466d39bc56b8b123a9c6e",
     .used_challenge =
         "876aa517ba83fdee65fcffdbca4c84eeae5d54f8041a1fc85c991e5bbb273137",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"h2qlF7qD_e5l_P_bykyE7q5dVPgEGh_IXJkeW7snMTc\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":true,\"extraData\":\"clientDataJSON may be extended with add"
         "itional fields in the future, such as this: 92pcTVD0Aby-q4dtmj6efg\"}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50500000000",
     .signature =
         "3046022100eb12fcf23b12764c0f122e22371fab92e283879fd798f38ee1841c951b6e40e7022100c76237ff9db77b3c56f3"
         "0837cda6a09acfa2e915544e609c0733b1184036d1cf",
     .framed = true},
    {.name = "topOrigin",
     .made_challenge =
         "4e1f4c6198699e33c14f192153f49d7e0e8e3577d5ac416c5f3adc92a41f27e5",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"Th9MYZhpnjPBTxkhU_Sdfg6ONXfVrEFsXzrckqQfJ-U\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":true,\"topOrigin\":\"https://example.com\"}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b5410000000097586fd09799a76401c2004550"
         "99ef2a0020b8ad59b996047ab18e2ceb57206c362da57458793481f4a8ebf101c7ca7cc0f1a5010203262001215820a1c47c"
         "1d82da4ebe82cd72207102b380670701993bc35398ae2e5726427fe01d22582086c1080d82987028c7f54ecb1b01185de243"
         "b359294a0ed210cd47480f0adc88",
     .used_challenge =
         "d54a5c8ca4b62a8e3bb321e3b2bc73856f85a10150db2939ac195739eb1ea066",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"1UpcjKS2Ko47syHjsrxzhW-FoQFQ2yk5rBlXOeseoGY\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":true,\"topOrigin\":\"https://example.com\",\"extraData\":\"c"
         "lientDataJSON may be extended with additional fields in the future, such as this: UiFoJMVRQHDAFWFi4v"
         "xUpQ\"}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50500000000",
     .signature =
         "3045022100b5a70c81780d5fcc9a4f2ae9caae99058f8accaf58b91fb59329646c28ac6ffc022012e101c165db3c8e9957f0"
         "c54dd6ca9b56bc3bd2f280bd2faa6c1d02c6e5c171",
     .framed = true},
    {.name = "very long credential id",
     .made_challenge =
         "1113c7265ccf5e65124282fa1d7819a7a14cb8539aa4cdbec7487e5f35d8ec6c",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"ERPHJlzPXmUSQoL6HXgZp6FMuFOapM2-x0h-XzXY7Gw\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":false}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b549000000008f3360c2cd1b0ac14ffe0795c5"
         "d2638e03ff3a761a4e1674ad6c4305869435c0eee9c286172c229bb91b48b4ada140c0863417031305cce5b4a27a88d7fe72"
         "8a5f5a627de771b4b40e77f187980c124f9fe832d7136010436a056cce716680587d23187cf1fc2c62ae86fc3e508ee9617f"
         "fc74fbc10488ec16ec5e9096328669a898709b655e549738c666c1ae6281dc3b5f733c251d3eefb76ee70a3805ca91bcc18e"
         "49c8dc7f63ebcb486ba8c3d6ab52b88ff72c6a5bb47c32f3ee8683a3ddc8abf60870448ec8a21b5bdcb183c7dead87025557"
         "5a6df96eb1b6a2a1019780cba9e4887b17ff1164bbbcc10eb0d86ed75984cd3fa3419103024507dfd9ce8f92c56af7914cb0"
         "bb50b87ba82a312bb7dcd93028dbdcd6adb266979667158335171e3682d37755701edbf9d872846a291d49e57ef09da1ec63"
         "7f5052ed2aa7407f7e61827468e94b461844f4c67be5fa9c6055a566f8fdfc29d4bf78a9ff275f552cc68ba543fa3962eea3"
         "6fd1ea8453764577d021d0a181efc1f6100ab2e4110039e21ee16970bda7432b6134492155afc126295b3a2eccd12c66a68e"
         "340969e995e3e8c9c476e395cfc21203414110779474f1c9797406637dbe414f132519d3bf0ce4f01734ef0e1a12c3ad604f"
         "f15d766b1624db6a5a7ccbff7bc35c9908df94aba277e0af48f04ff3d16381c47e5a37ed3988a67a3b1ecaa926336b33391f"
         "ff04128f869991c9fabd905b6fe3ceef5f8b630ec1c5d2636d5b1961ad5ca5004170f6f5e482792aad989b0287fe91e5c479"
         "403397152f1fa56aa79b156eb47e6c8ea3eb175c34cfb38ad8e772874639b1023d4d01395c94e55831671cc022aa6fa1e02a"
         "02c2e4abc776f6960e51f83b71a8c0f207b6a347573977812c9aa5480b0011aa739bd4b76c18c000cc4757cceccb920f007c"
         "40c00e37e5ab21476cd9f6054a8fffb55a108f5c706e2cea2049d81fd321ff47d2a5761b0800955ab1d4f4889f55a84e2601"
         "c684f17a4ade7453ea49591d0b59c8d9a765052f62219cf6ef4a5dd9539f0617d6ebbebce7c000455475d18449e25c49ef9a"
         "1e3efe18c09082ebe2058d7c347defaa92f0664553b805c7d76bbfce5f330aca220ac90a789380fc479ea0d8793205813cca"
         "590a912f699ad52f991a1bc0a503c3ec4b2a696719e3c26591a87127f7305cc7e72f4c8e39355ebb06a5b1042990f38710ee"
         "7aa612ee4374bb82e878585a70a96c2a6b47f101a4ff154be4fd76a3167577a5cc54d9167c154c69ac35485e44cc898b719e"
         "1be3cc9c0fb5624b8f8a0dae10947a41bf848b6c1bb33d1006ec077d7e286e3f2a7b4843716390119449fe2721e81a5ed233"
         "3d331c7120765da58fadae73c19d9a8c4509cf8ac1e9d98b799a5274509069739b5823f3fb496663820033426988eefca53e"
         "580e0f9e0dfe0992fc2e53a97e053639f98577058f995bdbd41cefdba50102032620012158203b8176b7504489cc593046d7"
         "988abb7905a742de6ac2cdc748a873c663e90cb12258201436d5edc9a75f23999eef9d5950a5c2455514ee1014084720f841"
         "a06b828a11",
     .used_challenge =
         "ef1deba56dce48f674a447ccf63b9599258ce87648e5c396f2ef0ca1da460e3b",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"7x3rpW3OSPZ0pEfM9juVmSWM6HZI5cOW8u8ModpGDjs\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":false}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50d00000000",
     .signature =
         "304502203ecef83fb12a0cae7841055f9f87103a99fd14b424194bbf06c4623d3ee6e3fd022100d2ace346db262b1374a6b7"
         "0faa51f518a42ddca13a4125ce6f5052a75bac9fb6",
     .framed = false},
    {.name = "packed attestation",
     .made_challenge =
         "c1184a5fddf8045e13dc47f54b61f5a656b666b59018f16d870e9256e9952012",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"wRhKX934BF4T3Ef1S2H1pla2ZrWQGPFthw6SVumVIBI\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":false,\"extraData\":\"clientDataJSON may be extended with"
         " additional fields in the future, such as this: 9a8bNYjKCgWrBXU-fCl1ag\"}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b54d00000000876ca4f52071c3e9b25509ef2c"
         "df7ed60020c9a6f5b3462d02873fea0c56862234f99f081728084e511bb7760201a89054a5a50102032620012158201cf27f"
         "25da591208a4239c2e324f104f585525479a29edeedd830f48e77aeae522582059e4b7da6c0106e206ce390c93ab98a15a5e"
         "c3887e57f0cc2bece803b920c423",
     .used_challenge =
         "b1106fa46a57bef1781511c0557dc898a03413d5f0f17d244630c194c7e1adb5",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"sRBvpGpXvvF4FRHAVX3ImKA0E9Xw8X0kRjDBlMfhrbU\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":false,\"extraData\":\"clientDataJSON may be extended with ad"
         "ditional fields in the future, such as this: AZMwyMxIbD8-uguFNp6r8Q\"}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50d00000000",
     .signature =
         "30450220694969d3ee928de6f02ef23a9c644d7d779916451734a94b432542f498a1ebe90221008b0819c824218a97152cd0"
         "99c55bfb1477b29d900a49a64018314f9bfccda163",
     .framed = false},
    {.name = "TPM attestation",
     .made_challenge =
         "cfc82cdf1ceee876120aa88f0364f0910193460cfb97a317b2fe090694f9a299",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"z8gs3xzu6HYSCqiPA2TwkQGTRgz7l6MXsv4JBpT5opk\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":false}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b54d000000004b92a377fc5f6107c4c85c190a"
         "dbfd990020ec27bec7521c894bbb821105ea3724c90e770cf1fa354157ef18d0f18f78bea9a5010203262001215820412026"
         "98c9d9753fb4bb3f27cd09fe6b8afdb76438ee2ae54d7c9dade10d864b225820d8735115cdb330a63ea1d6e43d5000f4bd56"
         "f99bce83ee1d73301fc270116d07",
     .used_challenge =
         "00093b66c21d5b5e89f7a07082118907ea3e502d343b314b8c5a54d62db202fb",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"AAk7ZsIdW16J96BwghGJB-o-UC00OzFLjFpU1i2yAvs\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":false}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50d00000000",
     .signature =
         "3045022060dc76b1607ec716c6e5eba8d056695ed6bc47b2e3d7a729c34e759e3ab66aa0022100d010a9e8fddcb64c439dfd"
         "ca628ddb33cf245d567d157d9f66f942601bed9b38",
     .framed = false},
    {.name = "Android key attestation",
     .made_challenge =
         "3de1f0b7365dccde3ff0cbf25e26ffa7baff87ef106c80fc865dc402d9960050",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"PeHwtzZdzN4_8MvyXib_p7r_h-8QbID8hl3EAtmWAFA\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":false,\"extraData\":\"clientDataJSON may be extended with"
         " additional fields in the future, such as this: VV1cQuR2qLM_amPfoHzL0g\"}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b55d00000000ade9705e1ce7085b899a540d02"
         "199bf800200a4729519788b6ed8a2d772b494e186244d8c798c052960dbc8c10c915176795a5010203262001215820991696"
         "57036d089a2a9821a7d0063d341f1a4613389359636efab5f3cbf1accf225820dd91c55543176ea99b644406dd1dd63774b6"
         "af65ac759e06ff40b1c8ab02df6b",
     .used_challenge =
         "e4ee05ca9dbced74116540f24ed9adc62aae8507560522844ffa7eea14f7af86",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"5O4Fyp287XQRZUDyTtmtxiquhQdWBSKET_p-6hT3r4Y\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":false,\"extraData\":\"clientDataJSON may be extended with ad"
         "ditional fields in the future, such as this: qxJxB-_xgrwyML618drSnA\"}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50900000000",
     .signature =
         "3045022100a2b5e37da43ceb63566f6e2817c6cbef261073d0cadfd213ff6229bd33ddea6c02203d77eb3202fc92b9b5bb84"
         "3ef082c7766f8c7f23194c92708ff2f3d1de765a8f",
     .framed = false},
    {.name = "Apple anonymous attestation",
     .made_challenge =
         "f7f688213852007775009cf8c096fda89d60b9a9fb5a50dd81dd9898af5a0609",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"9_aIIThSAHd1AJz4wJb9qJ1guan7WlDdgd2YmK9aBgk\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":false,\"extraData\":\"clientDataJSON may be extended with"
         " additional fields in the future, such as this: TjLPnpOaXQUrFNcbH2tTZA\"}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b54900000000748210a20076616a733b211433"
         "6fc38400209c4a5886af9283d9be3e9ec55978dedfdce2e3b365cab193ae850c16238fafb8a50102032620012158208a3d5b"
         "1b4c543a706bf6e4b00afedb3c930b690dd286934fe2911f779cc7761a225820f728e1aa3b0ff66692192daa776b83ddf8e3"
         "340d2d9a0eabdfc324eb3e2f136c",
     .used_challenge =
         "d3eb2964641e26fed023403a72dde093b19c4ba9008c3f9dd83fcfd347a66d05",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"0-spZGQeJv7QI0A6ct3gk7GcS6kAjD-d2D_P00embQU\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":false}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50900000000",
     .signature =
         "3046022100ee35db795ce28044e1f8231d68b3d79a9882f7415aa35c1b5ac74d24251073c8022100dcc65691650a412d0cee"
         "f843710c09827acf26c7845bddac07eec95863e7fc4c",
     .framed = false},
    {.name = "FIDO U2F attestation",
     .made_challenge =
         "e074372990b9caa507a227dfc67b003780c45325380d1a90c20f81ed7d080c06",
     .made_client =
         "{\"type\":\"webauthn.create\",\"challenge\":\"4HQ3KZC5yqUHoiffxnsAN4DEUyU4DRqQwg-B7X0IDAY\",\"origin"
         "\":\"https://example.org\",\"crossOrigin\":false}",
     .made_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b54100000000afb3c2efc054df425013d5c88e"
         "79c3c10020a4ba6e2d2cfec43648d7d25c5ed5659bc18f2b781538527ebd492de03256bdf4a5010203262001215820b0d62d"
         "e6b30f86f0bac7a9016951391c2e31849e2e64661cbd2b13cd7d5508ad225820503b0bda2a357a9a4b34475a28e65b660b48"
         "98a9e3e9bbf0820d43494297edd0",
     .used_challenge =
         "f90c612981d84f599438de1a500f76926e92cc84bef8e02c6e23553f00485435",
     .used_client =
         "{\"type\":\"webauthn.get\",\"challenge\":\"-QxhKYHYT1mUON4aUA92km6SzIS--OAsbiNVPwBIVDU\",\"origin\":"
         "\"https://example.org\",\"crossOrigin\":false}",
     .used_device =
         "bfabc37432958b063360d3ad6461c9c4735ae7f8edd46592a5e0f01452b2e4b50100000000",
     .signature =
         "304402206172459958fea907b7292b92f555034bfd884895f287a76200c1ba287239137002204727b166147e26a21bbc2921"
         "d192ebfed569b79438538e5c128b5e28e6926dd7",
     .framed = false},
};
