#!/usr/bin/env python3
"""Train 64→1024→1024→10 FP32 MLP on a stratified split of sklearn load_digits."""
import base64
import json
import zlib
from pathlib import Path
import numpy as np
import sklearn
from sklearn.datasets import load_digits
from sklearn.model_selection import train_test_split
from sklearn.neural_network import MLPClassifier

def train(output):
    d=load_digits()
    x=d.data.astype(np.float32)/16
    train,test=train_test_split(np.arange(len(x)),test_size=.2,random_state=42,stratify=d.target)
    model=MLPClassifier(hidden_layer_sizes=(1024,1024),activation='relu',solver='adam',
                        max_iter=150,random_state=42)
    model.fit(x[train],d.target[train])
    w=np.concatenate([model.coefs_[0].T.ravel(),model.intercepts_[0],
                      model.coefs_[1].T.ravel(),model.intercepts_[1],
                      model.coefs_[2].T.ravel(),model.intercepts_[2]]).astype('<f4')
    encoded=lambda b:base64.b64encode(zlib.compress(b,9)).decode('ascii')
    payload={'architecture':[64,1024,1024,10],'train_count':len(train),'test_count':len(test),
             'split_seed':42,'sklearn_version':sklearn.__version__,
             'dataset':'UCI Optical Recognition of Handwritten Digits via sklearn load_digits',
             'dataset_doi':'10.24432/C50P49','dataset_license':'CC BY 4.0',
             'weights_f32le_zlib_b64':encoded(w.tobytes()),
             'test_pixels_u8_zlib_b64':encoded(d.data[test].astype('u1').tobytes()),
             'test_labels_u8_zlib_b64':encoded(d.target[test].astype('u1').tobytes())}
    Path(output).write_text(json.dumps(payload,indent=2)+'\n')
    print(f'Train {len(train)}, heldout {len(test)}, accuracy {model.score(x[test],d.target[test]):.6f}, weights {len(w)}')
if __name__=='__main__':train(Path(__file__).with_name('digits_large_model.json'))
